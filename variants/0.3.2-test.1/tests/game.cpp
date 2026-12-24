#include "host.hpp"
#include "screen.hpp"
#include <cassert>
static uint64_t clockMs=1000;
#define GetTickCount64() clockMs
#include "session.hpp"
#undef GetTickCount64
#include "estate_test.hpp"
#include "arcade_test.hpp"

using namespace ks;
namespace {
vise_host_api_v1 api{};
std::string save,words;
uint64_t generation=2;
int64_t bankCash=15000,localCash=400;
uint32_t seconds=23*3600,owner=0,blips=0;
uint32_t activePrompt=0;
int heals=0,stamina=0,focusLevel=20,waypoints=0,charges=0;
bool clockFails=false,failDeed=false,mission=false,readable=true;
bool phoneUp=false,onFoot=true,interact=false;
constexpr uint32_t tile=75;
uint32_t launch=0,focus=0,mapped=0,mappedGroup=0;
unsigned iconCount=0,removed=0,phoneBlocks=0,pauseBlocks=0,menuBlocks=0,uploads=0;
bool inCall=false,swapOnCharge=false;
Vec here{300,100,20};
std::string promptLabel;
bool takeBlack=true;
using world_detail::bits;
#include "lento_host.hpp"
#include "home_host.hpp"
#include "aftermath_test.hpp"
vise_status_t VISE_CALL native(void*,uint64_t h,vise_native_ctx_v1* c) {
    if(auto rc=fireMock::invoke(h,c);rc!=VISE_ERR_NOT_FOUND) return rc;
    if(auto rc=houseMock::invoke(h,c);rc!=VISE_ERR_NOT_FOUND) return rc;
    if(auto rc=accessMock::invoke(h,c);rc!=VISE_ERR_NOT_FOUND) return rc;
    auto& r=c->returns[0]; auto* a=c->args;
    c->return_count=2;
    switch(h) {
    case 0x6471F11FF69D8A77ULL: r=8; c->returns[1]=16;break;
    case 0xD1F0E9882BD42914ULL: case 0x0430B50DC8065BD9ULL: r=1;break;
    case 0x4C80A64DFE011982ULL: r=onFoot;break;
    case 0x7D0DA88AD501AD08ULL:r=inCall;break;
    case 0xBF7F4C4E327D05E8ULL:r=1;break;
    case 0x684259FCDFE3CE68ULL:return VISE_ERR_UNAVAILABLE;
    case 0x5649534553544F02ULL: r=mission;break;
    case 0x6C660BB25792A0F9ULL:
        r=bits(here.x)|(uint64_t(bits(here.y))<<32); c->returns[1]=bits(here.z);break;
    case 0x5649534543415331ULL:{
        assert(a[0]==bank || a[0]==wallet);
        auto& b=a[0]==bank?bankCash:localCash;
        if(int64_t(a[1])<0) {
            ++charges;
            if(swapOnCharge){++generation;save.clear();}
        }
        b+=int64_t(a[1]); assert(b>=0);
        r=b; break;
    }
    case 0x6A8DA5B50C5DE432ULL: r=mappedGroup==a[0] && mapped==a[1]; break;
    case 0xF863094301664992ULL: {
        assert(c->arg_count==3 && (a[0]==0 || a[0]==2) && a[2]==1);
        const unsigned group=a[0]==2 ? 2u : 1u;
        if(a[1]==0xDD833287) phoneBlocks|=group;
        if(a[1]==0x156F7119) menuBlocks|=group;
        if(a[1]==0xD82E0BD2) pauseBlocks|=group;
        if(a[1]==0x4A903C11) pauseBlocks|=group<<2;
        break;
    }
    case 0xED1BC94D87027417ULL:r=seconds; break;
    case 0x88FE2CC95483DAE3ULL:
        if(clockFails) return VISE_ERR_UNAVAILABLE;
        assert(a[1]==0 && a[2]==0); seconds+=uint32_t(a[0])*3600; break;
    case 0x158C3F087DC97878ULL:r=99; break;
    case 0x17CDB10CB8FF5BE9ULL:r=200; break;
    case 0x742054EA53D89812ULL:assert(a[2]==200); ++heals;break;
    case 0x76405DE098A97F2FULL:assert(a[2]==bits(1.f)); ++stamina;break;
    case 0xA062B76B21937A68ULL:r=1; break;
    case 0xCB46515410D66217ULL:r=bits(float(focusLevel));break;
    case 0x8C63A2329E25363CULL: focusLevel=std::min(100,focusLevel+30);break;
    case 0x09692FFDAAB262ACULL:r=++blips;break;
    case 0xB8555AB50D3C3625ULL:*(int32_t*)a[0]=0;break;
    case 0x43D5F41AED047FF0ULL:++waypoints;break;
    }
    return VISE_OK;
}
void installMocks(){
    api.invoke_native=native;
    api.log=[](void*,vise_log_level_t,vise_str_view_t s){puts(s.data);};
    host=&api;
    ui.size=sizeof ui;ui.ctx=&api;ui.version=1;
    ui.phone_is_open=[](void*,int32_t* open){*open=phoneUp;return VISE_OK;};
    ui.phone_app_add=[](void*,const char* id,const char* label,uint64_t image,uint32_t* out){
        assert(!strcmp(id,"keyside_homes") && !strcmp(label,"Keyside") && image==112);
        *out=tile;return phoneUp?VISE_OK:VISE_ERR_UNAVAILABLE;
    };
    ui.phone_app_remove=[](void*,uint32_t id){
        assert(id==tile);++removed;return VISE_OK;
    };
    ui.phone_app_poll=[](void*,uint32_t id,uint32_t* out){
        assert(id==tile);*out=launch;launch=0;return VISE_OK;
    };
    ui.phone_screen_state=[](void*,vise_gameui_phone_state_v1* state){
        state->home_active=phoneUp;state->overlay_token=owner;
        state->focused_app_id=focus;
        state->focused_app_kind=focus==tile?VISE_GAMEUI_PHONE_FOCUS_VISE_APP:VISE_GAMEUI_PHONE_FOCUS_STOCK_APP;
        state->native_overlay_busy=owner!=0;return VISE_OK;
    };
    ui.phone_overlay_set=[](void*,uint32_t token,int32_t active,const char*){
        owner=active?token:0;return VISE_OK;
    };
    ui.picture_rgba=[](void*,const char* name,uint32_t w,uint32_t height,const uint8_t* pixels,size_t len,uint64_t* id){
        if(!strcmp(name,"keyside_home_icon")){
            assert(w==256 && height==256 && len==262144 && pixels);
            assert(pixels[3]==0 && pixels[(128*256+128)*4+3]==255);
            ++iconCount;*id=112;
        } else {
            assert(w==512 && height==1024 && len==2097152 && pixels);
            ++uploads;*id=111;
        }
        return VISE_OK;
    };
    ui.picture_release=[](void*,uint64_t){return VISE_OK;};
    ui.save_data_get=[](void*,const char* name,uint64_t* gen,char* bytes,uint32_t cap,uint32_t* n,int32_t* present){
        assert(std::string(name)=="Keyside 1" && save.size()<=cap);
        *gen=generation;*present=readable?int(!save.empty()):-1;*n=uint32_t(save.size());
        memcpy(bytes,save.data(),save.size());return VISE_OK;
    };
    ui.save_data_set=[](void*,const char*,uint64_t gen,const char* buf,uint32_t len) {
        if(gen!=generation || !readable || (failDeed && len>12)) return VISE_ERR_NOT_FOUND;
        save.assign(buf,len);return VISE_OK;
    };
    ui.prompt_show=[](void*,const char* caption,uint32_t* id) {
        promptLabel=caption; *id=activePrompt=7;return VISE_OK;
    };
    ui.prompt_pressed=[](void*,uint32_t id,int32_t* pressed){
        assert(id==activePrompt);*pressed=interact;interact=false;return VISE_OK;
    };
    ui.prompt_hide=[](void*,uint32_t id){
        assert(activePrompt==id);activePrompt=0;promptLabel.clear();return VISE_OK;
    };
}
Hud hud;
Session game;
vise_draw_api_v1 paint{};
void frame(Keys k,int dt=40){
    clockMs+=dt;
    phoneBlocks=pauseBlocks=menuBlocks=0;
    hud.lastFrame=clockMs;
    game.step(clockMs,k,hud,false);
    words.clear();
    if(takeBlack) hud.draw(paint);
}
void step(char key=0,int dt=40){
    Keys k{};
    k.foreground=key!='!';
    k.hotels=key=='J';k.select=key=='A';k.back=key=='B';k.exit=key=='E';
    k.up=key=='U';k.down=key=='D';k.left=key=='L';k.right=key=='R';
    frame(k,dt);
}
void controllerTest(){
    Input input;
    const auto pad=[&](unsigned mask){
        auto k=input.sample(clockMs+16,0,mask,game.readBack());
        frame(k,16);
    };
    constexpr unsigned a=XINPUT_GAMEPAD_A,b=XINPUT_GAMEPAD_B,view=XINPUT_GAMEPAD_BACK;
    constexpr unsigned down=XINPUT_GAMEPAD_DPAD_DOWN;
    for(unsigned group:{0u,2u}) for(auto action:input_detail::backActions){
        mappedGroup=group;mapped=action;assert(input_detail::mappedBack());
    }
    mapped=0;assert(!input_detail::mappedBack());
    phoneUp=true;
    pad(0);pad(XINPUT_GAMEPAD_LEFT_THUMB);pad(0);
    pad(a);pad(0);
    assert(!owner && !phoneBlocks && !pauseBlocks);
    focus=tile;
    launch=tile;
    pad(a);
    assert(owner==tile && phoneBlocks==3 && pauseBlocks==15 && menuBlocks==3);
    const auto initial=uploads;
    launch=tile; // Held A and duplicate launch must not open a property.
    pad(a);pad(a);pad(0);
    assert(uploads==initial && !launch);
    pad(a);pad(0);pad(down);pad(0);pad(a);pad(0);pad(down);pad(0);
    pad(b|a); // B must win on Pay.
    assert(owner && !charges && !waypoints && pauseBlocks==15);
    pad(b);pad(0);pad(b);pad(0);assert(owner);
    pad(b); // Browse -> grid.
    assert(!owner && pauseBlocks==15 && phoneBlocks==3 && menuBlocks==3);
    pad(b);assert(!owner && pauseBlocks==15 && phoneBlocks==3);
    pad(0);assert(!phoneBlocks);
    pad(b); // A new B 48 ms later must reach iFruit, without pausing.
    assert(!owner && pauseBlocks==15 && !phoneBlocks && !menuBlocks);
    focus=0;pad(b);assert(pauseBlocks==15 && !phoneBlocks);
    phoneUp=false;pad(b);pad(b);assert(pauseBlocks==15 && !phoneBlocks);
    pad(0);assert(pauseBlocks==15 && !phoneBlocks);
    pad(0);
    assert(!pauseBlocks && !phoneBlocks && !game.readBack());
    phoneUp=true;focus=tile;launch=tile;pad(a);pad(0);pad(a);pad(0);
    pad(view);assert(!owner && pauseBlocks==15 && !charges);
    pad(view);assert(!phoneBlocks && pauseBlocks==15);
    pad(0);focus=123;pad(0);assert(!pauseBlocks && !game.readBack());
    launch=tile;focus=tile;pad(a);pad(0);pad(a);pad(0);
    frame(input.sample(clockMs+16,input_detail::closeApp,0),16);
    assert(!owner && !charges && !waypoints);
    pad(0);pad(0);assert(!pauseBlocks && !phoneBlocks);
    launch=tile;pad(a);pad(0);assert(owner);
    mappedGroup=2;mapped=0x156F7119;pad(0);
    assert(!owner && pauseBlocks==15 && phoneBlocks==3);
    mapped=0;pad(0);pad(0);assert(!pauseBlocks && !phoneBlocks);
    phoneUp=false;pad(0);
    puts("PASS: controller launch, nested B, hold/release, quick B to iFruit, pause groups 0/2, View and Esc");
}
void finishNight() {
    for(int n=0;n<10;++n) step(0,200);
}
void startRoom() {
    step(0,400);assert(activePrompt && promptLabel=="RENT A ROOM");
    interact=true;step();
    assert(words.find("$60")!=std::string::npos && words.find("$100")!=std::string::npos);
    assert(!activePrompt);
}
void ledgerTests(){
    Portfolio old;
    old.own[0]=true; old.hideHotels=true;
    old.desks[0].x+=2;old.beds[0].x+=1;
    Snapshot state=encode(old);
    Portfolio out;
    assert(decode(state,12+2*40,out) && out.hideHotels && out.own[0]);
    assert(out.beds[0].x==old.beds[0].x && out.desks[0].x==old.desks[0].x);
    assert(!decode(state,11,out));
    state.rows[1]=state.rows[0];
    assert(!decode(state,92,out));
    state.rows[0].pos.x+=600;assert(!decode(state,52,out));
    Ledger l;
    assert(l.sync()); failDeed=true;
    assert(!l.purchase(0) && !l.book.own[0] && bankCash==15000);
    failDeed=false;bankCash=1;
    assert(!l.purchase(0) && bankCash==1);
    bankCash=15000;save.clear();++generation;
    assert(!l.purchase(0) && bankCash==15000);
    readable=false; assert(!l.sync()); readable=true;
    save="future payload";++generation;
    assert(!l.sync() && save=="future payload");
    ++generation; save.clear();
    assert(l.sync());swapOnCharge=true;
    assert(!l.spend(wallet,60,[](){assert(false);return true;}));
    assert(save.empty() && localCash==340);
    swapOnCharge=false;localCash=400;charges=0;
}
#include "deeds_test.hpp"
#include "access_test.hpp"
void testLento() {
    using namespace houseMock;
    static_assert(std::size(lento::groups)==28 && std::size(lento::layers)==48);
    static_assert(homes[lentoIndex].cost==1 && lentoIndex==5);
    ++generation;save.clear();here={50,500,20};bankCash=5250;charges=0;
    resetWorld();step();step();
    Listings app;Portfolio p;
    app.list(p,false,lento::available());assert(app.count==homeCount);
    early=true;app.list(p,false,lento::available());
    assert(app.count==homeCount-1 && std::find(app.ids.begin(),app.ids.begin()+app.count,lentoIndex)==app.ids.begin()+app.count);
    early=false;maps[lento::shell]=false;assert(!lento::available());
    maps[lento::shell]=true;badQuery=true;assert(!lento::available());badQuery=false;
    phoneUp=true;launch=tile;focus=tile;step();assert(owner==tile);
    for(size_t i=0;i<lentoIndex;++i) step('D');
    step('A');step('D');step('A');step('A'); // cancel
    auto pay=[](){step('D');step('A');step('D');step('A');};
    assert(!charges && !writes && save.empty());
    early=true;pay();early=false;assert(!charges && !writes);
    mission=true;pay();mission=false;assert(!charges && !writes);
    bankCash=0;pay();assert(!charges && !writes);
    bankCash=5250;failDeed=true;pay();failDeed=false;
    assert(charges==1 && !writes && bankCash==5250);
    failRequest=true;pay();failRequest=false;
    Ledger unpaid;assert(unpaid.sync() && !unpaid.book.own[lentoIndex]);
    assert(charges==2 && bankCash==5250 && !maps[0] && !maps[1] && maps[lento::shell]);
    pay();
    Ledger owned;assert(owned.sync() && owned.book.own[lentoIndex]);
    assert(charges==3 && bankCash==5249 && !owned.purchase(lentoIndex));
    assert(maps[0] && maps[1] && maps[lento::shell] && !roomWrites);
    const auto saved=save;
    step('E');phoneUp=false;step(0,1500);
    const auto pending=writes;
    here=homes[lentoIndex].door;
    mission=true;step(0,1500);assert(writes==pending && !activePrompt);
    mission=false;cinematic=true;step(0,1500);assert(writes==pending);
    cinematic=false;step(0,1500);assert(writes==pending && !activePrompt);
    loaded=true;wrongRoom=true;step(0,1500);
    assert(writes==pending && !roomWrites && maps[lento::shell]);
    wrongRoom=false;badLayer=true;step(0,1500);badLayer=false;
    assert(writes==pending && !roomWrites && !activePrompt);
    step(0,500);assert(roomWrites==7 && maps[lento::shell]);
    step(0,500);assert(!maps[lento::shell] && !maps[3]);
    step(0,500);assert(activePrompt && promptLabel=="REST AT HOME");
    assert(words.find("house restored")!=std::string::npos);
    verifyLayout();const auto finished=writes;
    step(0,3200);assert(writes==finished && save==saved);
    // Stream away and back. A new interior must get its furniture again.
    here.x+=700;step(0,2500);assert(writes==finished && !activePrompt);
    here=homes[lentoIndex].inside;room[0]=false;step(0,2500);step(0,500);
    assert(writes==finished+1 && activePrompt);verifyLayout();
    // Never write to the old slot, or to a different save without the deed.
    readable=false;resetWorld();step(0,3000);assert(!writes && !activePrompt);
    readable=true;save.clear();++generation;step();step(0,6000);assert(!writes && !activePrompt);
    save=saved;++generation;early=true;step();step(0,5000);assert(!writes);
    early=false;step(0,1200);assert(maps[0] && maps[1] && maps[lento::shell]);
    step(0,16000);assert(!maps[0] && !maps[1] && maps[lento::shell] && !activePrompt);
    loaded=true;step(0,11000);step(0,500);step(0,500);verifyLayout();
    assert(activePrompt && bankCash==5249 && charges==3 && saved==save);
    puts("PASS: Key Lento sale, cancellation, refund, delayed stream, identity, missions, reload and 76 restoration states");
}
void play(){
    paint.size=sizeof paint;
    paint.viewport_width=1920;paint.viewport_height=1080;
    paint.draw_rect=[](void*,float,float,float,float,float,float,float,float,float){};
    paint.draw_text=[](void*,float,float,vise_str_view_t text,float,float,float,float,float,int32_t){
        words.append(text.data,text.len);
    };
    game.init(L"");
    step();step();assert(blips==hotelCount && iconCount==1);
    launch=tile;step();assert(!owner);
    phoneUp=true;launch=tile+1;step();assert(!owner);
    controllerTest();
    phoneUp=true;focus=tile;launch=tile;step('A');assert(owner==tile);
    step('A');step('A');assert(waypoints==1 && !charges);
    step('D');step('A');step('A');assert(!charges); // default Cancel
    step('D');step('A');step('D');step('A');
    assert(charges==1 && bankCash==5250 && localCash==400);
    Ledger read;assert(read.sync() && read.book.own[0] && !read.purchase(0));
    assert(charges==1);
    step('B');step('B');assert(!owner);phoneUp=false;
    here=homes[0].door;
    step(0,400); assert(activePrompt && promptLabel=="REST AT HOME");
    interact=true;step();step('A');finishNight();
    assert(charges==1 && seconds==27*3600 && focusLevel==100 && heals==1 && stamina==1);
    here=hotels[0].door;
    mission=true;step(0,400);assert(!activePrompt);
    mission=false;onFoot=false;step(0,400);assert(!activePrompt);onFoot=true;
    inCall=true;step('A',400);assert(!activePrompt && charges==1);inCall=false;
    startRoom();step('B');assert(charges==1);
    startRoom();step('A');here.x+=8;finishNight();here.x-=8;assert(charges==1);
    startRoom();step('A');step('!');finishNight();assert(charges==1);
    startRoom();step('A');takeBlack=false;finishNight();step(0,500);takeBlack=true;
    assert(charges==1); // never debit before the HUD renders black
    startRoom();step('A');clockFails=true;finishNight();clockFails=false;
    assert(charges==2 && localCash==400 && seconds==27*3600);
    startRoom();step('D');step('A');finishNight();
    assert(charges==3 && localCash==300 && seconds==35*3600 && heals==2 && stamina==2);
    startRoom();step('A');finishNight();
    assert(charges==4 && localCash==240 && seconds==39*3600 && heals==3 && stamina==3);
    localCash=42; startRoom();step('A');assert(words.find("Not enough")!=std::string::npos);
    step('B'); assert(charges==4);
    here.x+=10;
    step('J',400);step('D');step('A');step('B');
    Ledger read2; assert(read2.sync() && read2.book.desks[0].x==here.x);
    localCash=400;startRoom();step('A');++generation;save.clear();finishNight();
    assert(localCash==400 && charges==4);
    here=homes[0].door;step(0,400);assert(!activePrompt);
    testLento();
    testLivingRoom();
    game.stop();
    assert(iconCount==1 && removed==1);
}
}
int main() {
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput gdi;
    assert(Gdiplus::GdiplusStartup(&token,&gdi,nullptr)==Gdiplus::Ok);
    installMocks();testEstate();testArcade();ledgerTests();testDeeds();testAccess();testAftermath();play();
    Gdiplus::GdiplusShutdown(token);
    puts("PASS: phone, purchase, rollback, saves, prompts, time, recovery, fades, GPS and desk moves");
}
