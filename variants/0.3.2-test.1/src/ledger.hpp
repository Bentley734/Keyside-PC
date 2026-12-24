#pragma once
#include "host.hpp"

namespace ks {
// One small, versioned VISE story record. Never key a deed to the order of
// the listings. A version we cannot read must remain completely untouched.
struct Portfolio {
    std::array<bool,homeCount> own{};
    std::array<Vec,homeCount> beds{};
    std::array<Vec,hotelCount> desks{};
    bool hideHotels=false;
    Portfolio() {
        for (size_t i=0;i<homeCount;++i) beds[i]=homes[i].inside;
        for (size_t i=0;i<hotelCount;++i) desks[i]=hotels[i].door;
    }
    bool validBed(size_t i,Vec p) const {
        return within(p,homes[i].inside,homes[i].cost>=250000 ? 18.f : 11.f,5);
    }
    bool validDesk(size_t i,Vec p) const {
        return within(p,hotels[i].door,65,8);
    }
};
struct Record { char id[24]; Vec pos; uint32_t type; };
struct Snapshot {
    uint32_t magic,hidden,count;
    Record rows[homeCount+hotelCount];
};
static_assert(sizeof(Snapshot)<=4096 && sizeof(Record)==40);
constexpr uint32_t magicV1=0x3130534b; // KS01, little-endian
constexpr uint32_t wallet=0x96F2DE61,bank=0x545AA73A;
inline Snapshot encode(const Portfolio& p) {
    Snapshot snap{magicV1,uint32_t(p.hideHotels),0,{}};
    auto add=[&](const Place& loc,Vec pos,uint32_t type) {
        auto& row=snap.rows[snap.count++];
        strcpy_s(row.id,loc.id);
        row.pos=pos;
        row.type=type;
    };
    for(size_t i=0;i<homeCount;++i) if(p.own[i]) add(homes[i],p.beds[i],1);
    for(size_t i=0;i<hotelCount;++i) if(!within(p.desks[i],hotels[i].door,.01f,.01f))
        add(hotels[i],p.desks[i],2);
    return snap;
}
inline bool decode(const Snapshot& snap,uint32_t bytes,Portfolio& dest) {
    if(snap.magic!=magicV1 || snap.hidden>1 || snap.count>std::size(snap.rows) ||
       bytes!=offsetof(Snapshot,rows)+snap.count*sizeof(Record)) return false;
    Portfolio p;
    p.hideHotels=snap.hidden!=0;
    std::array<bool,hotelCount> deskSeen{};
    for(size_t n=0;n<snap.count;++n) {
        const auto& r=snap.rows[n];
        if(!memchr(r.id,0,sizeof r.id)) return false;
        bool found=false;
        if(r.type==1) for(size_t i=0;i<homeCount;++i) if(!strcmp(r.id,homes[i].id)){
            if(p.own[i] || !p.validBed(i,r.pos)) return false;
            p.own[i]=true; p.beds[i]=r.pos; found=true;
        }
        if(r.type==2) for(size_t i=0;i<hotelCount;++i) if(!strcmp(r.id,hotels[i].id)){
            if(deskSeen[i] || !p.validDesk(i,r.pos)) return false;
            deskSeen[i]=true; p.desks[i]=r.pos; found=true;
        }
        if(!found) return false;
    }
    dest=p;
    return true;
}

inline int64_t cash(uint32_t account,int64_t delta=0) {
    vise_native_ctx_v1 c{};
    c.size=sizeof c; c.arg_count=2;
    c.args[0]=account; c.args[1]=uint64_t(delta);
    if(host->invoke_native(host->ctx,0x5649534543415331ULL,&c)!=VISE_OK ||
       c.return_count<1 || c.returns[0]>999999999ULL) return -1;
    return int64_t(c.returns[0]);
}

class Ledger {
    static constexpr auto key="Keyside 1";
    bool locked=false;
    bool stage(const Portfolio& p) const {
        auto snap=encode(p);
        auto length=uint32_t(offsetof(Snapshot,rows)+snap.count*sizeof(Record));
        return ready && ui.save_data_set(ui.ctx,key,generation,
            reinterpret_cast<const char*>(&snap),length)==VISE_OK;
    }
public:
    Portfolio book;
    bool ready=false;
    uint64_t generation=UINT64_MAX;
    std::string result;
    bool sync() {
        Snapshot snap{};
        uint32_t size=0;
        int32_t present=-1;
        uint64_t current=0;
        auto rc=ui.save_data_get(ui.ctx,key,&current,reinterpret_cast<char*>(&snap),
                                sizeof snap,&size,&present);
        if(rc!=VISE_OK || present<0 || present>1) {
            ready=false; result="Story save unavailable"; return false;
        }
        if(ready && current==generation) return true;
        Portfolio read;
        if(present && !decode(snap,size,read)) {
            ready=false; result="Unrecognized deed data"; return false;
        }
        if(current!=generation) locked=false;
        generation=current;
        ready=true;
        book=read;
        result.clear();
        log("Story records ready");
        return true;
    }
    bool sameSlot() {
        const auto before=generation;
        if(!ready || !sync() || before!=generation) {
            result="Story save changed"; return false;
        }
        return true;
    }
    bool store(const Portfolio& p) {
        if(!sameSlot() || !stage(p)) { result="Could not save changes"; return false; }
        book=p;
        return true;
    }
    // Check the exact spendable bucket both before and after booking. Restore
    // only a verified charge in this generation, never a guessed balance.
    template<typename Commit>
    bool spend(uint32_t account,int amount,Commit commit) {
        if(locked) { result="Payment locked. Reload save."; return false; }
        if(amount<=0 || !sameSlot() || !stage(book)) {
            result="Story save unavailable"; return false;
        }
        const auto chargedSlot=generation;
        const int64_t before=cash(account);
        if(before<0) { result="Account unavailable"; return false; }
        if(before<amount) { result=account==wallet ? "Not enough cash" : "Not enough in BuckMe"; return false; }
        const auto expected=before-amount;
        auto reported=cash(account,-amount);
        auto after=cash(account);
        if(after<0) after=cash(account);
        if(!sync() || generation!=chargedSlot) {
            log("Save changed during payment. No action applied to the new save.");
            result="Story save changed";
            return false;
        }
        if(after==expected && reported==expected && commit()) return true;
        if(after==before) { result="Payment declined"; return false; }
        if(after==expected && sameSlot() && generation==chargedSlot && cash(account)==expected) {
            cash(account,amount);
            if(cash(account)==before) {
                result="Cancelled. Payment returned."; return false;
            }
        }
        locked=true;
        log("Payment mismatch. Further charges blocked until story reload.");
        result="Check balance. Reload save.";
        return false;
    }
    template<class Start>
    bool purchase(size_t i,Start start) {
        if(i>=homeCount || !sameSlot() || book.own[i]) { result="Listing unavailable"; return false; }
        auto next=book; next.own[i]=true;
        return spend(bank,homes[i].cost,[&]{
            if(!stage(next)) return false;
            // Start streaming only after a verified debit and accepted deed.
            // A rejected initial request unwinds both. If the bridge cannot
            // undo the deed, retain it and retry the work instead of paying
            // out a refund for an owned home.
            if(!start()) {
                if(stage(book)) return false;
                log("Deed rollback unavailable. Keeping the deed and retrying repairs.");
            }
            book=next;
            return true;
        });
    }
    bool purchase(size_t i) {
        return purchase(i,[]{return true;});
    }
};
}
