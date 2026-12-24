// Independent native checks for the access and activities tests.
namespace accessMock {
constexpr uint64_t apt=0x40b48587b3137644;
uint64_t registered=0;
bool locked=true,held=false,fail=false;
bool wanted=false;
uint32_t pose=0,crimeMask=0;
int unlocks=0,releases=0,offenses=0,tasks=0,clears=0;
int plays=0,draws=0,stops=0,freed=0;
uint32_t loading=2,chan=0;
bool tvOpen=false,playing=false;
vise_status_t invoke(uint64_t h,vise_native_ctx_v1* c) {
    const auto a=c->args;
    auto& r=c->returns[0];
    c->return_count=1;
    switch(h) {
    case 0xF6740262543ACD06ULL:r=wanted?1:0;break;
    case 0xFE4F0AC3A113154BULL:
        assert(c->arg_count==1);r=registered && registered==a[0];break;
    case 0x3ADEA79DDF95AD81ULL:
        assert(registered && a[0]==registered);
        if(fail) return VISE_ERR_UNAVAILABLE;
        r=locked;break;
    case 0x395269F19E3F424EULL:
        assert(registered && a[0]==registered && c->arg_count==5 && a[1]==1 && a[3]==0);
        if(a[2]) {
            assert(a[2]==1 && !a[4] && locked && !mission);
            ++unlocks;locked=false;held=true;
        } else {
            assert(held && a[4]==1);
            ++releases;held=false;locked=true;
        }
        break;
    case 0x2A828C7687AE881BULL:{
        assert(!mission && !houseMock::cinematic && c->arg_count==6 && a[0]==8 && a[1]==16);
        assert(a[3]==8 && !a[4] && !a[5]);
        constexpr uint32_t trespass[]={0x55C70507,0xAEDE8E35,0xBA4373BD,0x5C172FE7,0xED68B0D1};
        auto it=std::find(std::begin(trespass),std::end(trespass),a[2]);
        assert(it!=std::end(trespass));
        crimeMask|=1u<<(it-std::begin(trespass));++offenses;break;
    }
    case 0x7F07AEBCA854B5CFULL:r=pose!=0;break;
    case 0xA837DD93CB2953EEULL:r=pose==a[2];break;
    case 0xCB50C32EB2E09E03ULL:
        assert(c->arg_count==12 && !pose && a[0]==8 && a[1]==16);
        assert(a[2]==0xDCB81ADD || a[2]==0xA16BAC02);
        assert(uint32_t(a[3])==bits(-2352.124f) && uint32_t(a[3]>>32)==bits(-5528.425f));
        assert(a[4]==bits(6.402f) && a[5]==0 && a[6]==UINT32_MAX && a[8]==1);
        pose=uint32_t(a[2]);++tasks;break;
    case 0xE9500D321E10C3EDULL:
        assert(pose==0xDCB81ADD || pose==0xA16BAC02);
        ++clears;pose=0;break;
    case 0x41A3B779106F0024ULL:
        assert(!tvOpen && c->arg_count==6);chan=uint32_t(a[0]);
        if(fail) r=UINT32_MAX;
        else {r=0;tvOpen=true;}
        break;
    case 0x0435B9DE747F9CE2ULL:assert(tvOpen && !a[0]);r=loading;break;
    case 0xA5016779EEC949E3ULL:assert(tvOpen && !playing && loading==2 && !a[0]);++plays;playing=true;break;
    case 0xC55C0C33D58CEC75ULL:assert(playing && c->arg_count==10 && !a[0]);++draws;break;
    case 0x2A7CF556B27DD496ULL:assert(playing && !a[0]);++stops;playing=false;break;
    case 0x1F33DC2C833FD48BULL:assert(tvOpen && !playing && !a[0]);++freed;tvOpen=false;break;
    default:return VISE_ERR_NOT_FOUND;
    }
    return VISE_OK;
}
}
