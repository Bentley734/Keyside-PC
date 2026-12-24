#pragma once
#include "residents.hpp"
#include "hud.hpp"

namespace ks::lento {
using world_detail::bits;
// World-space furniture in the intact house. Seat is the centre point
// on the bamboo sofa, 42 cm above its floor origin, facing the screen.
constexpr Vec bed{-2353.104f,-5535.567f,6.611f};
constexpr Vec seat{-2352.124f,-5528.425f,6.402f};
constexpr Vec tv{-2352.754f,-5525.034f,6.226f};
constexpr Vec console{-2353.301f,-5525.299f,6.146f};
inline bool nearLounge(Vec p) {
    return within(p,seat,2.25f,1.55f) || within(p,tv,2.f,1.65f) ||
           within(p,console,2.f,1.65f);
}

class Television {
    // Registered TV movie keys, with playback lengths in milliseconds.
    struct Program { uint32_t hash, length; };
    static constexpr Program schedule[]={
        {0xe86df2a0,387800}, // SHOW_DEST_MEET_P1
        {0xaa8f64fc,474630}, // SHOW_MACCA_EVID
        {0x0233319e,446170}, // SHOW_MACCA_RENT
        {0x6a56b1a1,305000}  // SHOW_TRN_TOUR_P2
    };
    size_t station=0;
    uint32_t movie=UINT32_MAX;
    uint64_t since=0;
    bool playing=false;
public:
    void stop() {
        if(movie>7) return;
        if(playing) {
            call(0x1EB7555E83290BD6ULL,{movie,bits(0.f)});
            call(0x2A7CF556B27DD496ULL,{movie});
        }
        call(0x1F33DC2C833FD48BULL,{movie});
        movie=UINT32_MAX;playing=false;
    }
    bool tune(uint64_t now,int change=0) {
        stop();
        const size_t n=std::size(schedule);
        station=(station+(change<0?n-1:change>0?1:0))%n;
        uint64_t handle=0;
        if(!call(0x41A3B779106F0024ULL,{schedule[station].hash,0,0,0,0,bits(0.f)},&handle)
           || uint32_t(handle)>7) return false;
        movie=uint32_t(handle);since=now;
        return true;
    }
    bool step(uint64_t now,const Keys& k,Panel& panel) {
        if(k.left || k.right || (playing && now-since>=schedule[station].length)) {
            if(!tune(now,k.left?-1:1)) return false;
        }
        if(!playing) {
            uint64_t state=0;
            if(movie>7 || !call(0x0435B9DE747F9CE2ULL,{movie},&state) ||
               uint32_t(state)==UINT32_MAX || now-since>=8000) return false;
            if(uint32_t(state)!=2) {panel.hint="Tuning TV...     B / Esc  Exit";return true;}
            if(!call(0x1EB7555E83290BD6ULL,{movie,bits(.5f)}) ||
               !call(0xAC491CAF5FD9421CULL,{movie,1}) ||
               !call(0xA5016779EEC949E3ULL,{movie})) return false;
            playing=true;since=now;
            log("Key Lento TV program loaded. Playback started.");
        }
        if(now-since<3000)
            panel.hint="CH 0"+std::to_string(station+1)+"     Left / Right  Channel     B / Esc  Exit";
        // Close-up view. No global channels or other TVs are changed.
        return call(0xC55C0C33D58CEC75ULL,{movie,bits(.5f),bits(.5f),bits(1.f),
                                          bits(1.f),bits(0.f),255,255,255,255});
    }
};

class LivingRoom {
    enum class Activity {Menu,Seated,Watching,Gaming};
    Activity action=Activity::Menu;
    int choice=0;
    Arcade arcade;
    Television television;
    uint64_t sitTime=0;
    uint32_t scenario=0;
    bool seated=false;
    bool usingSeat(Ped p) const {
        return scenario && equals(0xA837DD93CB2953EEULL,{p.lo,p.hi,scenario},1);
    }
    bool sit(Ped p,uint64_t now,bool watching) {
        if(scenario) return true;
        if(!equals(0x7F07AEBCA854B5CFULL,{p.lo,p.hi,0},0)) return false;
        const uint32_t pose=watching?0xA16BAC02u:0xDCB81ADDu;
        const auto xy=bits(seat.x)|(uint64_t(bits(seat.y))<<32);
        if(!call(0xCB50C32EB2E09E03ULL,{p.lo,p.hi,pose,xy,bits(seat.z),bits(0.f),
                UINT32_MAX,0,1,0,bits(-1.f),0})) return false;
        scenario=pose;sitTime=now;
        return true;
    }
public:
    void close(Ped p,bool sameStory) {
        if(sameStory) {
            television.stop();
            if(scenario && equals(0xD1F0E9882BD42914ULL,{p.lo,p.hi},1) && usingSeat(p)) {
                call(0xB0D524675C56D663ULL,{p.lo,p.hi});
                call(0xE9500D321E10C3EDULL,{p.lo,p.hi,0,0});
            }
        } else television={};
        scenario=0;seated=false;choice=0;action=Activity::Menu;
    }
    // An empty result keeps the room open. Failures unwind only our tasks.
    const char* step(uint64_t now,const Keys& k,Ped p,Vec here,Panel& panel) {
        panel.hotel=false;
        if(scenario) {
            if(usingSeat(p)) {
                if(!seated) log("Key Lento couch scenario verified.");
                seated=true;
            } else if(seated || now-sitTime>3500) {
                scenario=0;
                if(action==Activity::Seated || action==Activity::Menu)
                    return seated?"Standing up":"Seat unavailable";
                seated=false; // TV and console can also be used standing.
            }
        }
        if(action==Activity::Menu) {
            if(k.up || k.left) choice=(choice+2)%3;
            else if(k.down || k.right) choice=(choice+1)%3;
            else if(k.select) {
                if(choice==0) {
                    if(!sit(p,now,false)) return "Seat unavailable";
                    action=Activity::Seated;
                } else {
                    if(within(here,seat,2.25f,1.55f)) sit(p,now,choice==1);
                    if(choice==1) {
                        if(!television.tune(now)) return "TV signal unavailable";
                        action=Activity::Watching;
                    } else {
                        arcade.start(now);action=Activity::Gaming;
                        log("Key Lento Joystation opened Tide Run.");
                    }
                }
                return nullptr;
            }
            panel.kicker="KEY LENTO     /     JASON & LUCIA";
            panel.title="Living room";
            panel.count=3;panel.choice=choice;
            panel.rows[0]=scenario?"Relax on the couch":"Sit on the couch";
            panel.rows[1]="Watch TV";
            panel.rows[2]="Play Joystation";
            panel.footer=k.pad?"A  Select       B  Leave":"Enter  Select       Esc  Leave";
        } else if(action==Activity::Seated) {
            if(k.select && seated) {action=Activity::Menu;choice=1;}
            panel.hint=k.pad?"A  Activities       B  Stand up":"Enter  Activities       Esc  Stand up";
        } else if(action==Activity::Watching) {
            if(!television.step(now,k,panel)) return "TV signal unavailable";
        } else {
            arcade.step(now,k);
            panel.arcade=arcade;
        }
        return nullptr;
    }
};
}
