#pragma once
#include "world.hpp"

namespace ks {
struct Door { size_t home;uint64_t id;Vec position;bool exact; };
constexpr Door doors[]={
#include "doors.inc"
};
// Use the title's temporary scripted lock request. Never break a door,
// force a swing, set the permanent state or clear another bit on the door.
class KeysToHome {
    struct Change {bool held=false,confirmed=false;uint64_t retry=0;};
    std::array<Change,std::size(doors)> changes{};
    size_t last=homeCount;
    uint64_t next=0;
    static bool registered(uint64_t id) {
        return world_detail::equals(0xFE4F0AC3A113154BULL,{id},1);
    }
    static void release(uint64_t id,Change& c) {
        if(c.held && registered(id))
            world_detail::call(0x395269F19E3F424EULL,{id,1,0,0,1});
        c={};
    }
public:
    void leave() {
        if(last==homeCount) return;
        for(size_t n=0;n<changes.size();++n)
            if(changes[n].held) release(doors[n].id,changes[n]);
        last=homeCount;next=0;
    }
    void step(uint64_t now,size_t home,Vec pos,bool inside) {
        if(home!=last) leave();
        if(home>=homeCount || now<next) return;
        last=home;next=now+180;
        for(size_t n=0;n<changes.size();++n) {
            const auto& d=doors[n];
            if(d.home!=home) continue;
            auto& c=changes[n];
            const bool nearby=d.exact?within(pos,d.position,c.held?14.f:10.f,4.f)
                                   :inside || within(pos,homes[home].door,10.f,4.f);
            if(!nearby) {if(c.held) release(d.id,c);continue;}
            if(!registered(d.id)) {c={};continue;}
            uint64_t locked=0;
            if(!world_detail::call(0x3ADEA79DDF95AD81ULL,{d.id},&locked)) continue;
            if(!uint32_t(locked)) {
                if(c.held && !c.confirmed) {
                    char line[144]{};
                    snprintf(line,sizeof line,"%s unlocked door %016llx (verified).",homes[home].name,
                             static_cast<unsigned long long>(d.id));
                    log(line);
                    c.confirmed=true;
                }
            } else if(uint32_t(locked)==1 && now>=c.retry) {
                if(world_detail::call(0x395269F19E3F424EULL,{d.id,1,1,0,0})) {
                    c.held=true;
                    c.retry=now+900;
                }
            }
        }
    }
};
}
