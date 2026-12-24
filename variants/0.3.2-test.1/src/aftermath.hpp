#pragma once
#include "lento.hpp"

namespace ks::lento {
namespace detail {
using world_detail::bits;
inline uint64_t pairXY(Vec p) {return bits(p.x)|(uint64_t(bits(p.y))<<32);}

// 1.0.2.1, story000.rpf @ 35fc4c000, aft_keysstash. These two polygons
// cover the old fire scene. Never disable the normal safehouse areas.
// Resolve the two keys in each record separately from the runtime ID.
struct FireArea {
    uint32_t name,alternate;
    uint32_t held=0,matched=0;
    bool same(uint32_t id,uint32_t key) const {
        if(!id || id==UINT32_MAX || !equals(0x17FA81CF6B917402ULL,{id},key)) return false;
        const auto contains=[id](Vec p,uint32_t expected) {
            return equals(0x0EC7D28323E8FF56ULL,{id,pairXY(p),bits(p.z)},expected);
        };
        // Check a second point by the driveway and a negative control
        // outside the road. Global and neighboring areas fail closed.
        return contains(homes[lentoIndex].door,1) &&
               contains({-2336.2f,-5545.2f,2.7f},1) &&
               contains({-2260.f,-5530.f,3.f},0);
    }
    void release() {
        if(held && same(held,matched)) call(0x6C8431D01F4F5EDAULL,{held});
        held=matched=0;
    }
    void apply() {
        if(held && !same(held,matched)) held=matched=0;
        if(held) {
            // Reassert the same set membership if streaming resets it.
            call(0xED7D18ACFB48139FULL,{held});
            return;
        }
        for(auto key:{name,alternate}) {
            uint64_t raw=0;
            if(!call(0x07DF407B3A0722FFULL,{key},&raw)) continue;
            const auto id=uint32_t(raw);
            if(!same(id,key) || !call(0xED7D18ACFB48139FULL,{id})) continue;
            held=id;matched=key;
            char line[128]{};
            snprintf(line,sizeof line,"Key Lento fire area %08X matched by name and location. Requested suspension.",key);
            log(line);
            return;
        }
    }
};

struct Neighbors {
    std::array<Ped,32> list{};
    size_t count=0;
    static bool read(uintptr_t src,void* dest,size_t bytes) {
        SIZE_T done=0;
        return src>=0x10000 && src<=UINTPTR_MAX-bytes &&
            ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(src),
                              dest,bytes,&done) && done==bytes;
    }
    bool query(Ped player) {
        // VISE 1.0.2.1 managed nearby array. Its script-heap storage is
        // temporary. Copy the references now, before further native calls.
        alignas(16) uintptr_t result[8]{};
        uint64_t header[5]{};
        if(!call(0x8173B594DC070A03ULL,{player.lo,player.hi,
                 reinterpret_cast<uintptr_t>(result),UINT32_MAX}) ||
           !read(result[0],header,sizeof header)) return false;
        if((header[1]>>32)==32 && header[2]==sizeof(Ped))
            count=uint32_t(header[1]);
        else count=header[2];
        return count<=list.size() &&
               (!count || read(result[0]+sizeof header,list.data(),count*sizeof(Ped)));
    }
};

inline bool post(Vec p) {
    // Main house, rear dock, and the two guard stations on the drive.
    return within(p,{-2350.42f,-5530.54f,5.f},13.f,6.f) ||
           within(p,{-2356.8f,-5522.5f,2.f},7.f,4.f) ||
           within(p,{-2334.3f,-5545.3f,2.7f},8.5f,4.f);
}

enum class Detail { None, Specific, Ambient };
inline Detail identify(Ped ped,Ped player,Vec& at) {
    const world_detail::Args ref{ped.lo,ped.hi};
    if(!(ped.lo || ped.hi) || (ped.lo==player.lo && ped.hi==player.hi) ||
       !equals(0xD1F0E9882BD42914ULL,ref,1) || !equals(0xD225B15A307E896EULL,ref,1) ||
       !equals(0x73934974EDACB3CBULL,ref,0) ||
       !world_detail::readVec(0x6C660BB25792A0F9ULL,{ped.lo,ped.hi,1},at) || !post(at))
        return Detail::None;
    uint64_t model=0;
    if(!call(0x6DEF2C9A2589560CULL,ref,&model)) return Detail::None;
    // story000_script.rpf @ 318b000, aftermathkeysstash. Both variants
    // have the same two dedicated human models. Never touch the pet,
    // collectibles, the whole event thread or other mission characters.
    const bool named=model==0xBD638A89425A3A0EULL || model==0x8DD19707AD86545DULL;
    if(!named && !equals(0xCC532654BF7AE433ULL,ref,1)) return Detail::None;
    uint64_t tag=0;
    call(0xF6C8012824E056C7ULL,ref,&tag);
    const bool specific=named || uint32_t(tag)==0x54579039 || uint32_t(tag)==0x9f6da664 ||
        uint32_t(tag)==0x97df8b12 || uint32_t(tag)==0xaa262f9f ||
        equals(0x5B4D4934A2E49B9EULL,ref,0x44b0b194);
    if(!specific && (!equals(0xB24B442EEC7E6F09ULL,ref,0) ||
       !equals(0x7F07AEBCA854B5CFULL,{ped.lo,ped.hi,0},1))) return Detail::None;
    if(!equals(0x4C80A64DFE011982ULL,ref,1) ||
       !equals(0x7736AFC7CCE82124ULL,{ped.lo,ped.hi,0},0) ||
       !equals(0xBCC0D32988ADA440ULL,ref,0) ||
       !equals(0x9959D871B7A60E03ULL,{ped.lo,ped.hi,player.lo,player.hi},0))
        return Detail::None;
    return specific?Detail::Specific:Detail::Ambient;
}
}

// End the post-fire watch only on visits to a verified, repaired house.
// All state is transient. No story flags, wanted levels or save data.
class Aftermath {
    detail::FireArea outer{0x03953bb8,0x6c0e6e76},inner{0x8e252af8,0xd6d9544d};
    struct Watch { Ped ped{};Vec at{};uint64_t when=0;bool asked=false; };
    std::array<Watch,12> recent{};
    uint64_t areaAt=0,officersAt=0;
    bool visiting=false,scanFailed=false,scanConfirmed=false;
    static constexpr Vec road{-2295.6f,-5552.6f,2.2f};
    static bool moveStuckGuard(Ped ped,Vec playerPos) {
        // A scenario can immediately put an officer back on the same post.
        // Never move an ambient ped, a visible ped, or a vehicle occupant.
        // Require a safe navmesh point beyond both polygons and away from
        // the owner. Keep the two officers on separate sections of pavement.
        if(!equals(0x272487E09EC3EA2AULL,{ped.lo,ped.hi},0) ||
           !equals(0xCC532654BF7AE433ULL,{ped.lo,ped.hi},1)) return false;
        const Vec target{road.x,road.y+((ped.lo&1)?5.f:-5.f),road.z};
        alignas(16) float out[4]{};
        if(!equals(0x75BE663549E37178ULL,{detail::pairXY(target),detail::bits(target.z),
                    1,reinterpret_cast<uintptr_t>(out),16},1)) return false;
        Vec safe{out[0],out[1],out[2]+.5f};
        if(!world_detail::finite(safe) || !within(safe,target,12.f,4.f) ||
           safe.x< -2309.f || within(safe,playerPos,26.f,15.f)) return false;
        if(!call(0x53E25C7ADC65CCAEULL,{ped.lo,ped.hi,detail::pairXY(safe),
                    detail::bits(safe.z),0,0,0,detail::bits(-1.f)})) return false;
        Vec after{};
        return world_detail::readVec(0x6C660BB25792A0F9ULL,{ped.lo,ped.hi,1},after) &&
               within(after,safe,3.f,3.f);
    }
    void dismiss(Ped ped,Vec at,Vec playerPos,detail::Detail role,uint64_t now) {
        Watch* w=&recent.front();
        for(auto& item:recent) {
            if(item.ped.lo==ped.lo && item.ped.hi==ped.hi) {w=&item;break;}
            if(item.when<w->when) w=&item;
        }
        const bool known=w->ped.lo==ped.lo && w->ped.hi==ped.hi;
        if(known && w->asked && now-w->when<10000) return;
        if(known && w->asked && role==detail::Detail::Specific &&
           within(at,w->at,2.f,1.f) && moveStuckGuard(ped,playerPos)) {
            *w={ped,at,now,true};
            log("Key Lento post-fire officer verified away from the house.");
            return;
        }
        // A generic officer must be idle at the same post in two samples.
        if(role==detail::Detail::Ambient &&
           (!known || now-w->when>2000 || !within(at,w->at,1.f,1.f))) {
            *w={ped,at,now,false};return;
        }
        // Let them walk out along the road to the junction east of the
        // property. No deletion or change to dispatch.
        if(call(0x8705C177A43BB734ULL,{ped.lo,ped.hi,detail::pairXY(road),
                detail::bits(road.z),detail::bits(1.4f),0,0,0,0,detail::bits(0.f)})) {
            *w={ped,at,now,true};
            log(role==detail::Detail::Specific?
                "Key Lento post-fire guard asked to leave.":"Key Lento stationary officer asked to leave.");
        }
    }
public:
    void leave() {
        if(!visiting) return;
        outer.release();inner.release();
        recent={};areaAt=officersAt=0;visiting=scanFailed=scanConfirmed=false;
    }
    void step(uint64_t now,Ped player,Vec pos,bool eligible) {
        if(!eligible || !within(pos,homes[lentoIndex].inside,155.f,45.f)) {leave();return;}
        if(!visiting) log("Key Lento post-fire check started for restored home.");
        visiting=true;
        if(now>=areaAt) {
            areaAt=now+2500;
            outer.apply();inner.apply();
        }
        if(now<officersAt || !within(pos,homes[lentoIndex].inside,91.f,32.f)) return;
        officersAt=now+800;
        detail::Neighbors nearby;
        if(!nearby.query(player)) {
            if(!scanFailed) log("Key Lento nearby list unreadable. Skipping guard tasks and retrying.");
            scanFailed=true;
            return;
        }
        if(nearby.count && !scanConfirmed) {
            log("Key Lento nearby list received.");
            scanConfirmed=true;
        }
        for(size_t n=0;n<nearby.count;++n) {
            const auto ped=nearby.list[n];
            Vec point{};
            const auto role=detail::identify(ped,player,point);
            if(role!=detail::Detail::None) {
                dismiss(ped,point,pos,role,now);
            } else if(!detail::post(point) && within(point,road,110.f,20.f)) {
                // Only report a departure after observing the same ped off
                // the property. Losing sight of a streamed ped proves nothing.
                for(auto& w:recent) {
                    if(w.asked && w.ped.lo==ped.lo && w.ped.hi==ped.hi &&
                       now-w.when<=30000 && !within(point,w.at,12.f,10.f)) {
                        log("Key Lento officer observed away from the post.");
                        w={};
                        break;
                    }
                }
            }
        }
    }
};
}
