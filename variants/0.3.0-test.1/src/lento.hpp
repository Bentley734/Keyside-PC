#pragma once
#include "world.hpp"

namespace ks::lento {
// 1.0.2.1 only. Map group IDs, interior origin, chapter condition and
// appearance data adapted from sjackp/Home-Sweet-Home v0.4.0 (MIT).
// See HOME-SWEET-HOME-LICENSE.txt. No ownership or story flags are changed.
struct Group { uint64_t hash; bool enabled; };
constexpr size_t shell=2;
constexpr Group groups[] = {
    {0x084f4247a373a286, true},  // house interior and doors
    {0x2e4c4d8241503be9, true},  // intact exterior
    {0xb4f08ac777fa0164, false}, // fire
    {0x99830caa3b7c34fe, false}, // debris
    {0x0dc6d228cc76067f, true},  // completed roof
    {0x86757758db6c92fe, true},  // slats
    {0xf3e1c804c17cfd56, true},  // full steps
    {0xe92074ff9b7e0ebe, true}, {0x56cdebe726fd8479, true},
    {0x62888688717f4fc8, true}, {0x66a1f6cc61898b4f, true},
    {0x0ed5768e0eac609b, true},
    {0x43d2f9ebe902a6e4, false}, {0x3e38e20e78575e52, false},
    {0x994ad33f2b503562, false}, {0x41283224703da440, false},
    {0xa1569fe0cd1674a8, false}, {0x1ff441bc5f54b2f7, false},
    {0x6eb3f1a964f23721, false}, {0x3937bdc75984b2dc, false},
    {0x85117c758d87477c, false}, {0x5b7d8c204c71b2f0, false},
    {0x5194a42a8735acda, false}, {0x0d67a2fa495b1687, false},
    {0xe4189b2b7cb33c99, false}, {0xbdfe79241d48aef1, false},
    {0x3c1c9130ea8e3ec1, false}, {0x77b04bfeea855ac1, false}
};
struct Layer { uint32_t hash; bool enabled; };
constexpr Layer layers[] = {
    {0x4f0fab8b,true}, {0xc8688877,true}, {0x5a6d6ab7,true},
    {0x5fe36f79,true}, {0xd3968add,true}, {0xe960744f,true},
    {0xb1944400,false}, {0xd70191c4,false}, {0x06884c7b,false},
    {0x7880a5a0,false}, {0x70a232ad,false}, {0xee09f148,false},
    {0xd77f7717,false}, {0x78776d6e,false}, {0xe479904d,false},
    {0xf373bd48,false}, {0x94fd3f7a,false}, {0x560641bc,false},
    {0x4d96c241,false}, {0xa4eb6c43,false}, {0x870099a5,false},
    {0xf53c6278,false}, {0xa1c8f7fc,false}, {0x04adaf5e,false},
    {0x4e099afe,false}, {0x7dc00cdf,false}, {0x6895e28b,false},
    {0x683a7b42,false}, {0x5790d9ef,false}, {0x27d69b70,false},
    {0x39ee3f9f,false}, {0x8821f864,false}, {0x749bd158,false},
    {0x7ebe9bbf,false}, {0x88e0b003,false}, {0xe9642e47,false},
    {0x9521a742,false}, {0x4e123323,false}, {0x9e3bb22d,false},
    {0xce6e5524,false}, {0xc3d013a2,false}, {0xc64b28c7,false},
    {0x2462b9ed,false}, {0xab5c6c8c,false}, {0xfaec3800,false},
    {0xbda4f2b4,false}, {0xb3c5def6,false}, {0x1ab6612d,false}
};
constexpr uint64_t isActive=0xEF42C48328864646ULL;
constexpr uint64_t request=0x85651925A68983A5ULL;
constexpr uint64_t removeGroup=0x4BFEB469A5C1A308ULL;
constexpr uint64_t houseName=0xe2289c634905fbc6ULL;
constexpr uint64_t isLayer=0xEDA0A7BDCD7EF35DULL;
using world_detail::call;
using world_detail::equals;
inline bool pastChapterOne() {
    return equals(0xD0D3FDB70A5FEE95ULL,{0x01612dbb},0); // _CONDITION_IS_ACTIVE
}
inline bool available() {
    return pastChapterOne() && equals(isActive,{groups[shell].hash},1);
}
inline bool mainHouse(uint32_t id) {
    if(!id || !equals(0xA6086093FE83E4CEULL,{id},1) || // IS_VALID_INTERIOR
       !equals(0x2BA240376BEA9F2DULL,{id},1)) return false; // IS_INTERIOR_READY
    // The shed under the deck can also be returned at these coordinates.
    // The position output is a 16-byte vector, the name output is 64-bit.
    alignas(16) float pos[4]{};
    alignas(16) uint64_t name{};
    if(!call(0xC3D4FD797BAE1782ULL,{id,reinterpret_cast<uintptr_t>(pos),
                                     reinterpret_cast<uintptr_t>(&name)})) return false;
    return within({pos[0],pos[1],pos[2]},{-2350.426f,-5530.539f,5.982f},1.f,1.f);
}
inline uint32_t interior() {
    using world_detail::bits;
    uint64_t id=0;
    if(call(0xABBC7BD3B2060572ULL,{houseName},&id) && mainHouse(uint32_t(id))) return uint32_t(id);
    const auto xy=bits(-2353.3225f) | (uint64_t(bits(-5531.1045f))<<32);
    if(call(0xA3B96F8F322C9361ULL,{xy,bits(7.0013f)},&id) && mainHouse(uint32_t(id))) return uint32_t(id);
    return 0;
}

// All work runs on a VISE script tick. Never carry an interior handle or
// restore a previous slot's map snapshot into a freshly loaded story.
class Restoration {
    using Map=std::array<bool,std::size(groups)>;
    using Room=std::array<bool,std::size(layers)>;
    Map before{},changed{};
    bool started=false,complete=false;
    uint64_t next=0,waitingSince=0;

    static bool readMap(Map& current) {
        for(size_t i=0;i<current.size();++i) {
            uint64_t v=0;
            if(!call(isActive,{groups[i].hash},&v) || uint32_t(v)>1) return false;
            current[i]=uint32_t(v)!=0;
        }
        return true;
    }
    bool switchGroup(size_t i,const Map& current) {
        const auto g=groups[i];
        if(g.enabled==current[i]) return true;
        if(!call(g.enabled?request:removeGroup,{g.hash})) return false;
        changed[i]=true;
        return true;
    }
    void undoRequests() {
        // Reverse only our own changes, with the old shell back before
        // dropping the newly requested geometry.
        for(size_t i=changed.size();i-- > 0;) if(changed[i])
            call(before[i]?request:removeGroup,{groups[i].hash});
        changed.fill(false);
        started=false;
    }
    bool loadHouse(const Map& current) {
        return switchGroup(0,current) && switchGroup(1,current);
    }
    bool finish(const Map& current,uint32_t id) {
        // First read every layer. A failed query must not look like an
        // inactive set and cause a blind write to another building.
        Room room{};
        for(size_t i=0;i<room.size();++i) {
            uint64_t v=0;
            if(!call(isLayer,{id,layers[i].hash},&v) || uint32_t(v)>1) return false;
            room[i]=uint32_t(v)!=0;
        }
        bool verified=true;
        // Once the structural groups are present the burnt shell can go.
        // Cosmetic changes can take additional ticks to settle, and should
        // never keep the burnt and intact buildings visible together.
        for(size_t i=4;i<current.size();++i) {
            if(!switchGroup(i,current)) return false;
            if(current[i]!=groups[i].enabled) verified=false;
        }
        if(current[4] && current[5] && current[6]) {
            for(size_t i=shell;i<4;++i) {
                if(!switchGroup(i,current)) return false;
                if(current[i]) verified=false;
            }
        }
        for(size_t i=0;i<room.size();++i) {
            const auto l=layers[i];
            if(room[i]==l.enabled) continue;
            if(l.enabled ? !call(0xEE3128C6E8B2F554ULL,{id,l.hash,0,1})
                         : !call(0xF85AE000CC47E5D3ULL,{id,l.hash,1})) return false;
            verified=false;
        }
        return verified;
    }
public:
    bool ready() const {return complete;}
    void reset(uint64_t time) {
        *this={};
        next=time+3000; // wait for the story's own map initialization
    }
    bool begin(bool purchasing) {
        if(!pastChapterOne() || !readMap(before) || (purchasing && !before[shell])) return false;
        if(!loadHouse(before)) {undoRequests();return false;}
        started=true;
        next=waitingSince=0;
        log("Key Lento deed active. Requested the original house and exterior.");
        return true;
    }
    // Returns true only on the transition to fully verified restoration.
    bool tick(uint64_t time) {
        if(time<next) return false;
        next=time+1000;
        Ped player{}; Vec pos{};
        if(!freeRoam(player,pos,false) || !pastChapterOne()) {
            waitingSince=0;
            return false;
        }
        if(!within(pos,homes[lentoIndex].door,320.f,350.f)) {
            waitingSince=0;
            return false; // never pin a distant room into memory
        }
        if(!started && !begin(false)) return false;
        next=time+350;
        Map current{};
        if(!readMap(current)) {complete=false;return false;}
        const uint32_t id=current[0] && current[1] ? interior() : 0;
        if(id && finish(current,id)) {
            next=time+2000;
            waitingSince=0;
            if(complete) return false;
            complete=true;
            log("Key Lento restored. Verified 28 map groups and 48 interior sets.");
            return true;
        }
        complete=false;
        if(!current[0] || !current[1]) loadHouse(current);
        // An out-of-range interior is normal. If the building itself
        // cannot load at close range, unwind the pending map request.
        if(!within(pos,homes[lentoIndex].door,90.f,60.f)) waitingSince=0;
        else if(!waitingSince) waitingSince=time;
        else if(time-waitingSince>=15000) {
            if(!id && before[shell] && current[shell]) undoRequests();
            log("Key Lento is still waiting for the house. Retrying in 10 seconds.");
            waitingSince=0;
            next=time+10000;
        }
        return false;
    }
};
}
