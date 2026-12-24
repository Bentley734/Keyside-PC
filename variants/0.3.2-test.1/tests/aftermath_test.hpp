#pragma once

namespace fireMock {
bool enabled=false;
enum class AreaFault {None,Missing,Renamed,Outside,TooWide};
AreaFault fault=AreaFault::None;
int requests=0,restoredAreas=0,scans=0;
bool onScreen=true,unsafePoint=true,oversize=false;
int moves=0,safeChecks=0;
constexpr uint32_t exterior=0x03953bb8,interior=0xd6d9544d;
enum Actor : size_t {
    First,Second,Tagged,Assignment,Idle,Civilian,Story,Bystander,
    Offsite,Threat,Passenger,Dead,Moving,Player,Combat,Count
};
std::array<unsigned,Count> sent{};
struct Array {
    uint64_t header[5]{};
    Ped refs[Count]{};
} actors;
static_assert(offsetof(Array,refs)==40);
uint64_t xy(float x,float y) {return bits(x)|(uint64_t(bits(y))<<32);}

vise_status_t invoke(uint64_t h,vise_native_ctx_v1* c) {
    if(!enabled) return VISE_ERR_NOT_FOUND;
    const auto a=c->args;
    auto& r=c->returns[0];c->return_count=1;
    switch(h) {
    case 0x75BE663549E37178ULL: {
        assert(!onScreen && c->arg_count==5 && a[2]==1 && a[4]==16);
        ++safeChecks;
        auto dst=reinterpret_cast<float*>(a[3]);
        dst[0]=unsafePoint?-2351.f:-2295.6f;
        dst[1]=-5552.6f;dst[2]=2.2f;
        r=1;return VISE_OK;
    }
    case 0x07DF407B3A0722FFULL:
        assert(c->arg_count==1);
        if(fault==AreaFault::Missing) r=UINT32_MAX;
        else r=a[0]==exterior?71:a[0]==interior?72:0;
        return VISE_OK;
    case 0x17FA81CF6B917402ULL:
        assert(c->arg_count==1 && (a[0]==71 || a[0]==72));
        r=fault==AreaFault::Renamed?0:a[0]==71?exterior:interior;
        return VISE_OK;
    case 0x0EC7D28323E8FF56ULL:
        assert(c->arg_count==3 && (a[0]==71 || a[0]==72));
        if(a[1]==xy(-2260.f,-5530.f)) r=fault==AreaFault::TooWide;
        else if(a[1]==xy(-2336.2f,-5545.2f)) r=fault!=AreaFault::Outside;
        else {
            const auto door=homes[lentoIndex].door;
            assert(a[1]==xy(door.x,door.y));r=1;
        }
        return VISE_OK;
    case 0xED7D18ACFB48139FULL:case 0x6C8431D01F4F5EDAULL:
        assert(c->arg_count==1 && (a[0]==71 || a[0]==72) && fault==AreaFault::None);
        if(h==0xED7D18ACFB48139FULL) ++requests; else ++restoredAreas;
        return VISE_OK;
    case 0x8173B594DC070A03ULL:
        assert(c->arg_count==4 && a[0]==8 && a[1]==16 && a[3]==UINT32_MAX);
        ++scans;
        actors.header[1]=scans%2==1?uint64_t(Count)|(32ULL<<32):0;
        actors.header[2]=scans%2==1?16:Count;
        if(oversize) {actors.header[1]=0;actors.header[2]=33;}
        for(size_t i=0;i<Count;++i) actors.refs[i]={100+i,200+i};
        *reinterpret_cast<uintptr_t*>(a[2])=reinterpret_cast<uintptr_t>(&actors);
        return VISE_OK;
    }
    if(c->arg_count<2 || a[0]<100 || a[0]>=100+Count || a[1]!=a[0]+100)
        return VISE_ERR_NOT_FOUND;
    const auto i=static_cast<size_t>(a[0]-100);
    switch(h) {
    case 0xD1F0E9882BD42914ULL:case 0xD225B15A307E896EULL:r=1;break;
    case 0x73934974EDACB3CBULL:r=i==Player;break;
    case 0x272487E09EC3EA2AULL:r=onScreen || i!=Tagged;break;
    case 0x53E25C7ADC65CCAEULL:
        assert(i==Tagged && !onScreen && !unsafePoint && !mission && !accessMock::wanted);
        assert(c->arg_count==8 && a[2]==xy(-2295.6f,-5552.6f));
        ++moves;break;
    case 0x6C660BB25792A0F9ULL:
        assert(c->arg_count==3 && a[2]==1);
        if(i==Offsite) r=xy(-2330.f,-5520.f);
        else if(i==Tagged && moves) r=xy(-2295.6f,-5552.6f);
        else if(i==Moving && scans%2==0) r=xy(-2332.f,-5545.2f);
        else if(i==Second) r=xy(-2356.8f,-5522.5f);
        else r=xy(-2336.2f,-5545.2f);
        c->returns[1]=bits(2.7f);c->return_count=2;break;
    case 0x6DEF2C9A2589560CULL:
        r=i==First || i==Offsite?0xBD638A89425A3A0EULL:i==Second?0x8DD19707AD86545DULL:123;break;
    case 0xCC532654BF7AE433ULL:r=i!=Civilian && i!=First && i!=Second;break;
    case 0xF6C8012824E056C7ULL:r=i==Tagged || i==Civilian?0x54579039:0;break;
    case 0x5B4D4934A2E49B9EULL:r=i==Assignment?0x44b0b194:0;break;
    case 0xB24B442EEC7E6F09ULL:r=i==Story || i<Idle;break;
    case 0x7F07AEBCA854B5CFULL:r=i!=Bystander;break;
    case 0x4C80A64DFE011982ULL:r=i!=Passenger;break;
    case 0x7736AFC7CCE82124ULL:r=i==Dead;break;
    case 0xBCC0D32988ADA440ULL:r=i==Threat;break;
    case 0x9959D871B7A60E03ULL:r=i==Combat;break;
    case 0x8705C177A43BB734ULL:
        assert(!mission && !accessMock::wanted && i<=Idle);
        assert(c->arg_count==10 && a[2]==xy(-2295.6f,-5552.6f) && a[3]==bits(2.2f));
        assert(a[4]==bits(1.4f) && !a[5] && !a[6] && !a[7] && !a[8] && !a[9]);
        ++sent[i];break;
    default:return VISE_ERR_NOT_FOUND;
    }
    return VISE_OK;
}
}

void testAftermath() {
    using namespace fireMock;
    const auto old=here;
    enabled=true;
    for(auto problem:{AreaFault::Missing,AreaFault::Renamed,AreaFault::Outside,AreaFault::TooWide}) {
        fault=problem;
        lento::detail::FireArea area{exterior,0x6c0e6e76};
        area.apply();area.release();
        assert(!requests && !restoredAreas);
    }
    fault=AreaFault::None;
    Portfolio p;
    lento::Residents residents;
    uint64_t t=3000;
    residents.reset(t);
    auto tick=[&](bool ready=true) {residents.step(t+=1000,p,ready);};
    here=homes[lentoIndex].door;
    tick();p.own[lentoIndex]=true;
    tick(false);
    mission=true;tick();mission=false;
    accessMock::wanted=true;tick();accessMock::wanted=false;
    houseMock::early=true;tick();houseMock::early=false;
    here.x+=300;tick();here=homes[lentoIndex].door;
    assert(!requests && !scans);
    tick();
    assert(scans==1 && requests==2 && !sent[Idle]);
    assert(sent[First]==1 && sent[Second]==1 && sent[Tagged]==1 && sent[Assignment]==1);
    tick();tick();
    assert(scans==3 && sent[Idle]==1);
    for(size_t i=0;i<Count;++i) assert(sent[i]==unsigned(i<=Idle));
    accessMock::wanted=true;tick();accessMock::wanted=false;
    assert(restoredAreas==2 && scans==3);
    tick();assert(requests==4);
    mission=true;tick();mission=false;
    assert(restoredAreas==4);
    tick();here.x+=300;tick();assert(restoredAreas==6);
    here=homes[lentoIndex].door;tick();
    residents.reset(t);assert(restoredAreas==8);
    t+=3000;tick();
    t+=10000;tick();assert(!moves && !safeChecks);
    onScreen=false;tick();assert(!moves && !safeChecks);
    t+=10000;tick();assert(!moves && safeChecks==1);
    unsafePoint=false;here={-2295.6f,-5552.6f,2.7f};
    t+=10000;tick();assert(!moves && safeChecks==2);
    here=homes[lentoIndex].door;
    t+=10000;tick();assert(moves==1 && safeChecks==3);
    t+=10000;tick();assert(moves==1 && safeChecks==3);
    residents.reset(t);
    const auto before=sent;
    oversize=true;t+=3000;tick();assert(sent==before);
    oversize=false;tick();assert(sent[First]==before[First]+1);
    residents.reset(t);
    enabled=false;here=old;
    puts("PASS: verified fire areas, post-fire guards, offscreen relocation, stationary cops, bystanders, wanted and story transitions");
}
