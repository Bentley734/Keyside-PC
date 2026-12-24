#pragma once
#include "ledger.hpp"
#include "input.hpp"

namespace ks {
enum class Page { Browse, Detail, Confirm, Deed };
enum class Action { None, Close, Route, Buy, Bed, Reset };
struct Listings {
    Page page=Page::Browse;
    bool mine=false, pad=false;
    size_t cursor=0, choice=0;
    std::array<size_t,homeCount> ids{};
    size_t count=0;
    int64_t balance=-1;
    uint64_t revision=1;
    std::string message;
    size_t id() const {return ids[cursor];}
    void list(const Portfolio& p,bool owned,bool offerLento=true) {
        mine=owned;
        page=Page::Browse;
        choice=cursor=count=0;
        for(size_t i=0;i<homeCount;++i) {
            if(i==lentoIndex && !mine && !offerLento) continue;
            if(p.own[i]==mine) ids[count++]=i;
        }
        message.clear();
        ++revision;
    }
    void received(const Portfolio& p,size_t property) {
        list(p,true);
        while(cursor+1<count && id()!=property) ++cursor;
        page=Page::Deed;
    }
    Action move(const Keys& k) {
        if(pad!=k.pad){ pad=k.pad; ++revision; }
        if(!(k.select || k.back || k.up || k.down || k.left || k.right)) return Action::None;
        ++revision;
        message.clear();
        if(k.back) {
            if(page==Page::Browse) return Action::Close;
            page=page==Page::Confirm ? Page::Detail : Page::Browse;
            choice=0;
        } else if(page==Page::Browse) {
            if(k.left || k.right) return Action::Reset;
            if(!count) return Action::None;
            if(k.up) cursor=(cursor+count-1)%count;
            else if(k.down) cursor=(cursor+1)%count;
            else if(k.select) page=Page::Detail;
        } else if(page==Page::Deed) {
            if(k.select) { page=Page::Detail; choice=0; return Action::Route; }
        } else if(k.up || k.down || k.left || k.right) choice=1-choice;
        else if(k.select) {
            if(page==Page::Confirm) {
                const bool pay=choice==1;
                choice=0; page=Page::Detail;
                if(pay) return Action::Buy;
            } else if(choice==0) return Action::Route;
            else if(mine) return Action::Bed;
            else { choice=0; page=Page::Confirm; }
        }
        return Action::None;
    }
};
}
