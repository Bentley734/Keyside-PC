#pragma once
#include "lento.hpp"
#include "ledger.hpp"
#include "doors.hpp"
#include "aftermath.hpp"

namespace ks::lento {
// Key Lento IDs, record layout and callback signatures adapted from
// Home Sweet Home v0.4.0 (MIT, see HOME-SWEET-HOME-LICENSE.txt).
constexpr uint32_t property=0x85e736e9, estate=0x4fdf20e8;
constexpr uint32_t jason=0x072b3ff4, lucia=0xd058819f;
inline uint32_t resident() {
    uint64_t who=0;
    if(!call(0x6BB683FC651CCE47ULL,{0},&who)) return 0; // local player slot
    return uint32_t(who)==jason || uint32_t(who)==lucia ? uint32_t(who) : 0;
}
struct Ownership {
    uintptr_t table=0, row=0;
    uint32_t present=0;
    std::array<uint32_t,4> guid{};
    std::array<uint32_t,16> owners{};
    size_t size=0;
    bool active=false;
    bool contains(uint32_t who) const {
        return std::find(owners.begin(),owners.begin()+size,who)!=owners.begin()+size;
    }
    bool shared() const { return active && contains(jason) && contains(lucia); }
    bool same(const Ownership& b) const {
        return table==b.table && row==b.row && guid==b.guid && present==b.present;
    }
};

// VISE supplies the matched game image. Use only the game's property
// callbacks on its script tick. Never edit an inventory, pointer or save.
class Estate {
    struct Entry {
        uint32_t key,present,capacity,size;
        uintptr_t owners;
        uint8_t reserved[16];
        uint32_t home;
        std::array<uint32_t,4> guid;
        uint8_t active,pad[3];
    };
    static_assert(sizeof(Entry)==64 && offsetof(Entry,home)==0x28 && offsetof(Entry,active)==0x3c);
    struct Registry {uintptr_t table; uint16_t count;};
    uintptr_t base=0;
    static constexpr uintptr_t addAt=0x2ad14b0,removeAt=0x2ad2270,activeAt=0x2ad1bd0,registryAt=0x7bd5a40;
    static bool readBytes(uintptr_t from,void* dest,size_t bytes) {
        SIZE_T got=0;
        return from>=0x10000 && from<=UINTPTR_MAX-bytes &&
            ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(from),dest,bytes,&got)
            && got==bytes;
    }
    template<size_t N>
    static bool matches(uintptr_t address,const uint8_t (&expected)[N]) {
        uint8_t bytes[N]{};
        return readBytes(address,bytes,N) && !std::memcmp(bytes,expected,N);
    }
public:
    bool bind() {
        if(base) return true;
        vise_target_image_info_v1 image{};
        image.size=sizeof image;
        if(!host || !host->target_image || host->target_image(host->ctx,&image)!=VISE_OK ||
           !image.build.data || std::string_view(image.build.data,image.build.len)!="1.0.2.1" ||
           image.coff_timestamp!=1794606036 || image.image_size<registryAt+sizeof(Registry) ||
           !image.base_address || image.base_address>UINTPTR_MAX-image.image_size) return false;
        const auto b=image.base_address;
        static constexpr uint8_t ownerCode[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x98,1,0};
        static constexpr uint8_t activeCode[]={0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xd0,0,0,0,0x0f};
        if(!matches(b+addAt,ownerCode) || !matches(b+removeAt,ownerCode) ||
           !matches(b+activeAt,activeCode)) return false;
        base=b;
        return true;
    }
    bool read(Ownership& out) const {
        Registry reg{};
        if(!base || !readBytes(base+registryAt,&reg,sizeof reg) || !reg.count || reg.count>4096 ||
           !reg.table || reg.table>UINTPTR_MAX-sizeof(Entry)*reg.count) return false;
        // Read small contiguous chunks, validating the exact property and
        // estate keys. No registry pointers are retained between ticks.
        std::array<Entry,32> rows{};
        for(size_t i=0;i<reg.count;i+=rows.size()) {
            const auto n=std::min<size_t>(rows.size(),reg.count-i);
            if(!readBytes(reg.table+i*sizeof(Entry),rows.data(),n*sizeof(Entry))) return false;
            for(size_t j=0;j<n;++j) {
                const auto& e=rows[j];
                if(e.key!=property) continue;
                if(e.home!=estate || e.size>e.capacity || e.capacity>64 ||
                   e.size>out.owners.size() || e.active>1) return false;
                out={};
                out.table=reg.table; out.row=reg.table+(i+j)*sizeof(Entry);
                out.present=e.present; out.guid=e.guid; out.active=e.active!=0; out.size=e.size;
                return !e.size || readBytes(e.owners,out.owners.data(),e.size*sizeof(uint32_t));
            }
        }
        return false;
    }
    void owner(uint32_t who,bool add) const {
        using Fn=void(*)(uint32_t,uint32_t);
        reinterpret_cast<Fn>(base+(add?addAt:removeAt))(who,property);
    }
    void activate(bool active) const {
        using Fn=void(*)(uint32_t,bool);
        reinterpret_cast<Fn>(base+activeAt)(property,active);
    }
};

template<class Backend>
bool share(Backend& game) {
    Ownership initial{};
    if(!game.read(initial)) return false;
    if(initial.shared()) return true;
    const size_t missing=size_t(!initial.contains(jason))+size_t(!initial.contains(lucia));
    if(initial.size+missing>initial.owners.size()) return false;
    Ownership now=initial;
    const auto current=[&]{return game.read(now) && initial.same(now);};
    auto undo=[&]{
        for(auto who:{lucia,jason}) {
            if(!current()) return;
            if(!initial.contains(who) && now.contains(who)) game.owner(who,false);
        }
        if(current() && now.active!=initial.active) game.activate(initial.active);
    };
    for(auto who:{jason,lucia}) {
        if(now.contains(who)) continue;
        game.owner(who,true);
        if(!current() || !now.contains(who)) {undo();return false;}
    }
    if(!now.active) game.activate(true);
    if(current() && now.shared()) return true;
    undo();
    return false;
}

// A deed covers only the lot and floors at that address. Moving the rest
// spot, changing the order of listings or routing to a gate can't move it.
struct Lot {
    struct Point {float x,y;};
    float low,high;
    Point corners[4];
    bool contains(Vec p) const {
        if(!world_detail::finite(p) || p.z<low || p.z>high) return false;
        bool positive=false,negative=false;
        for(size_t i=0;i<4;i++) {
            const auto a=corners[i],b=corners[(i+1)%4];
            const auto side=(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
            positive|=side>0;
            negative|=side<0;
        }
        return !(positive && negative);
    }
};
inline constexpr Lot lots[]={
#include "lots.inc"
};
static_assert(std::size(lots)==homeCount);

// The saved Keyside deed grants both protagonists access to each custom
// address. Only Key Lento also has an entry in the game's estate registry.
class Residents {
    Estate game;
    KeysToHome keys;
    Aftermath watch;
    uint64_t checkAt=0,scanAt=0;
    bool announced=false,warned=false;
    uint32_t visiting=0;
    size_t address=homeCount;
public:
    void reset(uint64_t now) { watch.leave();keys.leave();*this={};checkAt=now+3000; }
    void purchased() {scanAt=checkAt=0;}
    void step(uint64_t now,const Portfolio& book,bool repairsReady=false) {
        if(now<scanAt && (!book.own[lentoIndex] || now<checkAt)) return;
        if(std::none_of(book.own.begin(),book.own.end(),[](bool own){return own;})) {
            watch.leave();keys.leave();return;
        }
        Ped p{}; Vec pos{};
        if(!freeRoam(p,pos,false,true) ||
           !equals(0x6F9A64F38E2B40A7ULL,{},0) ||
           !equals(0x91C7DC428878E14FULL,{},0)) {
            scanAt=now+100;
            if(checkAt<=now) checkAt=scanAt;
            watch.leave();keys.leave();
            visiting=0;
            return;
        }
        const bool restored=book.own[lentoIndex] && pastChapterOne();
        // Owners keep their keys while wanted. Leave an active pursuit alone.
        const bool clear=equals(0xF6740262543ACD06ULL,{p.lo,p.hi},0);
        if(restored && clear && now>=checkAt) {
            checkAt=now+3000;
            const bool ok=game.bind() && share(game);
            if(ok && !announced) log("Key Lento estate verified active with both Jason and Lucia as owners.");
            if(!ok && !warned) log("Key Lento ownership not verified. Retrying. Local entry protection remains enabled.");
            announced=ok;warned=!ok;
        }
        scanAt=now+250;
        size_t place=homeCount;
        bool inside=false;
        for(size_t i=0;i<homeCount;++i) {
            if(!book.own[i] || (i==lentoIndex && !restored)) continue;
            if(!within(pos,homes[i].inside,155.f,45.f)) continue;
            scanAt=now;
            if(pos.z<lots[i].low || pos.z>lots[i].high) continue;
            inside=lots[i].contains(pos);
            place=i;
            if(inside) break;
        }
        const bool visit=clear && restored && repairsReady && within(pos,homes[lentoIndex].inside,155.f,45.f);
        const auto who=place!=homeCount || visit ? resident():0;
        watch.step(now,p,pos,visit && who);
        keys.step(now,who?place:homeCount,pos,inside);
        if(!who || !clear || place==homeCount ||
           !(inside || within(pos,homes[place].door,1.65f,1.5f) ||
             (visit && place==lentoIndex && detail::post(pos)))) {visiting=0;return;}
        bool ok=true;
        // Five crime records have the trespass category (0x41AAC99D)
        // in 1.0.2.1. The effect expires at the end of the current frame.
        for(auto crime:{0xAEDE8E35u,0x55C70507u,0x5C172FE7u,0xBA4373BDu,0xED68B0D1u})
            if(!call(0x2A828C7687AE881BULL,{p.lo,p.hi,crime,8,0,0})) ok=false;
        if(who!=visiting || address!=place) {
            char msg[160]{};
            snprintf(msg,sizeof msg,"%s entry protection %s for %s.",homes[place].name,
                ok?"active":"failed",who==jason?"Jason":"Lucia");
            log(msg);
            visiting=who;address=place;
        }
    }
};
}
