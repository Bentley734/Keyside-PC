#pragma once
#include "phone.hpp"
#include "world.hpp"
#include "living.hpp"
#include "screen.hpp"
#include "hud.hpp"

namespace ks {
enum class Mode { Idle, Homes, Desk, Directory, Sleep, Living };
enum class Spot { Default, Bed, Lounge };
struct Site {
    bool hotel=false;
    size_t index=0;
    Spot spot=Spot::Default;
    bool operator==(Site b) const {return hotel==b.hotel && index==b.index && spot==b.spot;}
    const char* label() const {
        if(spot==Spot::Bed) return "SLEEP IN BED";
        if(spot==Spot::Lounge) return "USE LIVING ROOM";
        return hotel?"RENT A ROOM":"REST AT HOME";
    }
    const Place& place() const {return hotel ? hotels[index] : homes[index];}
};
class Session {
    Phone phone;
    Pins pins;
    art::Screen screen;
    Listings market;
    Ledger ledger;
    lento::Restoration repairs;
    lento::Residents residents;
    lento::LivingRoom room;
    Mode mode=Mode::Idle;
    uint64_t now=0,slot=UINT64_MAX,scanAt=0,pinAt=0,balanceAt=0,quietUntil=0;
    uint64_t started=0,noticeUntil=0;
    uint32_t prompt=0;
    Site site;
    Ped guest{};
    int choice=0;
    int64_t pocket=-1;
    bool atSite=false,booked=false;
    bool checkedListing=false;
    bool waitSelect=false,waitBack=false,waitExit=false,returned=false,closingPress=false;
    std::string notice;
    Panel panel;

    void tell(const std::string& text) {
        notice=text; noticeUntil=now+3400;
    }
    void hide() {
        if(prompt) ui.prompt_hide(ui.ctx,prompt);
        prompt=0;
    }
    void leave(bool sameStory=true) {
        hide();
        if(mode==Mode::Living) room.close(guest,sameStory);
        returned=waitBack=waitExit=waitSelect=closingPress=false;
        if(mode==Mode::Homes) {
            phone.close();
            quietUntil=0;
        } else if(mode!=Mode::Idle) quietUntil=now+200;
        if(mode!=Mode::Idle) scanAt=0;
        mode=Mode::Idle;
        atSite=false; booked=false;
        panel={};
    }
    void updatePins() {
        auto& p=ledger.book;
        for(size_t i=0;i<hotelCount;++i) {
            auto& loc=hotels[i];
            if(p.hideHotels) pins.remove(loc.id);
            else pins.add(loc.id,loc.name,p.desks[i],true);
        }
        for(size_t i=0;i<homeCount;++i) if(p.own[i]) {
            auto& loc=homes[i];
            pins.add(loc.id,loc.name,loc.door,false);
        }
        pinAt=now+4000;
    }
    bool closeEnough(Site s,Vec pos) const {
        const auto& p=ledger.book;
        if(s.hotel) return within(pos,p.desks[s.index],4.25f,2.6f);
        if(s.index==lentoIndex) {
            if(!p.own[lentoIndex] || !repairs.ready() || !lento::resident()) return false;
            if(s.spot==Spot::Bed) return within(pos,lento::bed,2.4f,1.55f);
            if(s.spot==Spot::Lounge) return lento::nearLounge(pos);
        }
        return p.own[s.index] && (within(pos,p.beds[s.index],3.5f) ||
                                 within(pos,homes[s.index].door,3.5f));
    }
    bool locate(Vec pos,Site& out) const {
        if(ledger.book.own[lentoIndex] && repairs.ready() && lento::lots[lentoIndex].contains(pos)) {
            for(auto which:{Spot::Bed,Spot::Lounge}) {
                Site furniture{false,lentoIndex,which};
                if(closeEnough(furniture,pos)) {out=furniture;return true;}
            }
        }
        for(size_t i=0;i<homeCount;++i) if(closeEnough({false,i},pos)){
            out={false,i}; return true;
        }
        for(size_t i=0;i<hotelCount;++i) if(closeEnough({true,i},pos)){
            out={true,i}; return true;
        }
        return false;
    }
    size_t closest(Vec pos) const {
        float best=1.e20f; size_t found=0;
        for(size_t i=0;i<hotelCount;++i) {
            Vec d=ledger.book.desks[i];
            float x=d.x-pos.x,y=d.y-pos.y;
            if(x*x+y*y<best){best=x*x+y*y; found=i;}
        }
        return found;
    }
    void browse(bool owned) {
        const bool offer=!owned && !ledger.book.own[lentoIndex] && lento::available();
        market.list(ledger.book,owned,offer);
    }
    void listings(Keys k) {
        if(!phone.alive()){
            leave();
            if(k.backHeld || k.exitHeld) {
                input_detail::suppressPause();
                returned=closingPress=true;
            }
            return;
        }
        blockInputs(false);
        if(waitSelect) {
            waitSelect=k.selectHeld;
            if(waitSelect) k.select=false;
        }
        const auto action=k.exit ? Action::Close : market.move(k);
        if(action==Action::Close) {
            leave();
            returned=closingPress=true;
            waitBack=k.backHeld;
            waitExit=k.exitHeld;
            log(k.exit?"Exited to iFruit":"Back to iFruit");
            return;
        }
        if(action==Action::Reset) browse(!market.mine);
        if(action==Action::Buy || action==Action::Route || action==Action::Bed){
            Ped p{}; Vec pos{};
            auto i=market.id();
            if(!freeRoam(p,pos,action==Action::Bed)) {
                market.message="Available in free roam";
            } else if(action==Action::Route) {
                market.message=waypoint(homes[i].door)?"Route set":"GPS unavailable";
            } else if(action==Action::Bed) {
                auto next=ledger.book;
                if(i==lentoIndex && !repairs.ready()) market.message="Visit after repairs finish";
                else if(!next.own[i] || !next.validBed(i,pos)) market.message="Stand inside this home";
                else {
                    next.beds[i]=pos;
                    market.message=ledger.store(next)?"Rest spot saved":ledger.result;
                }
            } else {
                if(i==lentoIndex && !lento::available()) {
                    market.message="Restoration unavailable";
                } else if(ledger.purchase(i,[&]{return i!=lentoIndex || repairs.begin(true);})) {
                    market.received(ledger.book,i);
                    residents.purchased();
                    pinAt=0;
                } else market.message=ledger.result;
                balanceAt=0;
            }
        }
        if(now>=balanceAt){
            balanceAt=now+650;
            int64_t available=cash(bank);
            if(available!=market.balance){market.balance=available; ++market.revision;}
        }
        auto rgba=screen.paint(market);
        if(!rgba || !phone.present(rgba,market.revision)){
            log("Could not display homes. Released the phone.");
            leave();
        }
    }
    bool validateGuest(Ped& who) {
        Vec here{};
        return availableOnFoot(who,here) && who.lo==guest.lo && who.hi==guest.hi &&
               closeEnough(site,here);
    }
    int price() const {return site.hotel ? (choice==0 ? 60 : 100) : 0;}
    void desk(const Keys& k) {
        blockInputs(true);
        if(k.back) {leave(); return;}
        Ped who{};
        if(!validateGuest(who)) {leave();return;}
        if(k.up || k.down || k.left || k.right) {choice=1-choice; notice.clear();}
        else if(k.select){
            if(site.hotel && cash(wallet)<price()){
                tell("Not enough cash in wallet");
            } else {
                mode=Mode::Sleep; started=now; booked=false;
                notice.clear();return;
            }
        }
        if(now>=balanceAt && site.hotel){ pocket=cash(wallet);balanceAt=now+600; }
        panel.hotel=site.hotel;
        panel.kicker=site.hotel?"RENT A ROOM     /     CASH  "+dollars(pocket):site.label();
        panel.title=site.place().name;
        panel.count=2; panel.choice=choice;
        panel.rows[0]=site.hotel?"4 hours     $60":"4 hours     Free";
        panel.rows[1]=site.hotel?"8 hours     $100":"8 hours     Free";
        panel.footer=!notice.empty()?notice:(k.pad?"A  Select       B  Cancel":"Enter  Select       Backspace  Cancel");
    }
    void living(const Keys& k) {
        blockInputs(true);
        Ped who{};Vec pos{};
        if(k.back || !freeRoam(who,pos,false) || who.lo!=guest.lo || who.hi!=guest.hi ||
           !closeEnough(site,pos) || !lento::pastChapterOne() ||
           !world_detail::equals(0x7D0DA88AD501AD08ULL,{who.lo,who.hi,0},0)) {
            leave();return;
        }
        if(auto failure=room.step(now,k,who,pos,panel)) {leave();tell(failure);}
    }
    void sleep(const Keys& k,Hud& hud) {
        blockInputs(true);
        auto elapsed=now-started;
        if(!booked) {
            Ped who{};
            if(k.back || !validateGuest(who)) {leave();return;}
            if(elapsed>2300) {leave();tell("Rest cancelled");return;}
            // Wait for a rendered black frame, not just the passage of time.
            if(elapsed>=560 && hud.lastBlack.load()>=started+400) {
                const int hours=choice?8:4;
                bool ok=site.hotel ? ledger.spend(wallet,price(),[&]{return advance(hours);})
                                   : (ledger.sameSlot() && advance(hours));
                if(!ok) {
                    leave();tell(site.hotel?ledger.result:"Clock unavailable");
                    return;
                }
                booked=true;
                started=now;
                if(!refill(who)) tell("Rested. Some stats could not refill.");
                else tell(std::string("Rested for ")+std::to_string(hours)+" hours");
            }
            panel.fade=std::min(1.f,elapsed/400.f);
        } else {
            panel.fade=1.f-std::clamp((float(elapsed)-300.f)/560.f,0.f,1.f);
            if(elapsed>=860) leave();
        }
    }
    void directory(const Keys& k) {
        blockInputs(true);
        Ped who{};Vec pos{};
        if(k.back || k.hotels || !availableOnFoot(who,pos)){leave();return;}
        size_t& i=site.index;
        if(k.left || k.right) {
            i=(i+(k.left?hotelCount-1:1))%hotelCount;
            choice=0; notice.clear();
        } else if(k.up || k.down) {choice=(choice+(k.up?3:1))%4; notice.clear();}
        else if(k.select) {
            if(choice==0) {
                tell(waypoint(ledger.book.desks[i])?"Route set":"GPS unavailable");
                leave();return;
            }
            auto next=ledger.book;
            if(choice==1 && !next.validDesk(i,pos)) {
                tell("Stand within 65 m of this entrance");
            } else {
                if(choice==1) next.desks[i]=pos;
                if(choice==2) next.desks[i]=hotels[i].door;
                if(choice==3) next.hideHotels=!next.hideHotels;
                if(ledger.store(next)){pinAt=0; tell("Saved");}
                else tell(ledger.result);
            }
        }
        panel.kicker="HOTELS     /     "+std::to_string(i+1)+" OF "+std::to_string(hotelCount);
        panel.title=std::string("<   ")+hotels[i].name+"   >";
        panel.count=4;panel.choice=choice;
        panel.rows[0]="Get directions";
        panel.rows[1]="Set reception here";
        panel.rows[2]="Reset reception";
        panel.rows[3]=ledger.book.hideHotels?"Show hotel icons":"Hide hotel icons";
        panel.footer=!notice.empty()?notice:"Left / Right   Hotel       Up / Down   Option";
    }
    void idle(const Keys& k,bool phoneUp,bool launch) {
        if(returned) {
            // Keep the original press inside Keyside until release. A fresh
            // B belongs to iFruit, even if less than 200 ms have passed.
            waitBack=waitBack && k.backHeld && !k.back;
            waitExit=waitExit && k.exitHeld && !k.exit;
            if(waitBack) input_detail::suppressBack();
            if(waitExit) input_detail::suppressView();
            // Focus and the phone object can disappear before the second
            // B is released. Protect its release frame too. Leave Start
            // usable when no Back or Exit gesture is in progress.
            const bool held=k.backHeld || k.exitHeld;
            if(closingPress || held) input_detail::suppressPause();
            closingPress=held;
            returned=held || (phoneUp && phone.onTile() && !launch);
        }
        if(phoneUp){
            hide(); atSite=false; scanAt=0;
            if(!launch || k.back || k.exit || k.backHeld || k.exitHeld) return;
            Ped p{}; Vec pos{};
            if(!freeRoam(p,pos,false)) {panel.hint="Homes available in free roam";return;}
            if(!phone.open()) {panel.hint="Phone is busy";return;}
            mode=Mode::Homes; browse(false); market.pad=k.pad;
            balanceAt=0; panel={};
            log("Opened Keyside listings");
            Keys initial{}; initial.pad=k.pad;
            listings(initial);
            waitSelect=k.selectHeld;
            return;
        }
        if(now<quietUntil) {blockInputs(true);return;}
        if(now>=scanAt || k.hotels) {
            scanAt=now+145;
            Vec pos{}; Ped p{};
            if(!availableOnFoot(p,pos)) {hide(); atSite=false; return;}
            if(!checkedListing) {
                checkedListing=true;
                for(size_t i=0;i<homeCount;++i) if(ledger.book.own[i]) {
                    char message[120]{};
                    snprintf(message,sizeof message,"Shared deed loaded for Jason and Lucia at %s.",homes[i].name);
                    log(message);
                }
                if(ledger.book.own[lentoIndex]) log("Key Lento deed found in this save.");
                else log(lento::available() ? "Key Lento available for purchase in this save."
                                           : "Key Lento unavailable. The post-fire check did not pass.");
            }
            if(now>=pinAt) updatePins();
            if(k.hotels) {
                hide(); site={true,closest(pos)}; choice=0;
                mode=Mode::Directory; notice.clear();
                directory(Keys{});return;
            }
            Site here;
            if(!locate(pos,here)) {hide();atSite=false;return;}
            if(!atSite || !(site==here)) {
                hide();site=here;
                if(site.spot==Spot::Bed) log("Key Lento bed in reach.");
                if(site.spot==Spot::Lounge) log("Key Lento living room in reach.");
            }
            atSite=true;
            if(!prompt) {
                uint32_t id=0;
                if(ui.prompt_show(ui.ctx,site.label(),&id)==VISE_OK)
                    prompt=id;
            }
        }
        if(!atSite)return;
        int32_t pressed=0;
        if(prompt && ui.prompt_pressed(ui.ctx,prompt,&pressed)!=VISE_OK) hide();
        if(!prompt){
            panel.hotel=site.hotel;
            panel.hint=std::string("Enter / A    ")+site.label();
        }
        if(pressed || k.select){
            Vec pos{};
            hide();
            if(!availableOnFoot(guest,pos) || !closeEnough(site,pos)) {atSite=false;return;}
            mode=site.spot==Spot::Lounge?Mode::Living:Mode::Desk; choice=0; balanceAt=0;
            notice.clear(); panel={};
            Keys initial{}; initial.pad=k.pad;
            if(mode==Mode::Living) living(initial);
            else desk(initial);
        }
    }
public:
    void init(const std::wstring& root) {
        screen.init(root);
    }
    bool readBack() const {return mode==Mode::Homes || returned;}
    void step(uint64_t time,Keys k,Hud& hud,bool menuOpen) {
        now=time;
        panel={};
        if(now>=noticeUntil) notice.clear();
        phone.idle();
        const bool launch=phone.pollLaunch(screen.icon());
        pins.tick();
        if(mode!=Mode::Homes && mode!=Mode::Idle && k.exit) k.back=true;
        const bool current=ledger.sync() && slot==ledger.generation;
        if(current) residents.step(now,ledger.book,repairs.ready());
        if(!current) {
            leave(false);
            if(slot!=UINT64_MAX) pins.clear();
            slot=ledger.ready ? ledger.generation : UINT64_MAX;
            repairs.reset(now);
            residents.reset(now);
            checkedListing=false;
            pinAt=scanAt=0; notice.clear();
            if(!ledger.ready && k.foreground && (k.hotels || launch))
                panel.hint=ledger.result;
        } else if(!k.foreground || menuOpen || !hud.ready(now)) {
            leave();
        } else {
            if(ledger.book.own[lentoIndex] && repairs.tick(now)) {
                if(mode==Mode::Homes && market.page!=Page::Browse && market.id()==lentoIndex) {
                    market.message="House restored";
                    ++market.revision;
                } else if(mode==Mode::Idle) tell("Key Lento house restored");
            }
            int32_t up=0;
            if(ui.phone_is_open(ui.ctx,&up)!=VISE_OK) {leave();}
            else if(mode==Mode::Homes) listings(k);
            else if(mode==Mode::Idle) idle(k,up!=0,launch);
            else if(up) leave();
            else if(mode==Mode::Desk) desk(k);
            else if(mode==Mode::Directory) directory(k);
            else if(mode==Mode::Living) living(k);
            else sleep(k,hud);
            if(mode==Mode::Idle && !notice.empty() && !up) panel.hint=notice;
        }
        hud.publish(panel,now);
    }
    void stop() {
        leave(); residents.reset(now);pins.clear(); phone.shutdown();screen.clear();
    }
};
}
