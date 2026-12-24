// VISE tick fixture. Keep the ABI expectations independent of the plugin.
namespace houseMock {
uint32_t character=0x072B3FF4;
bool early=false,cinematic=false,loaded=false,wrongRoom=false;
bool badLayer=false,badQuery=false,failRequest=false;
std::array<bool,28> maps{};
std::array<bool,48> room{};
int writes=0,roomWrites=0;
void resetWorld() {
    maps.fill(false);
    maps[2]=maps[3]=maps[14]=true;
    room.fill(false);room.back()=true;
    writes=roomWrites=0;
    loaded=false;
}
void verifyLayout() {
    for(size_t i=0;i<maps.size();++i) assert(maps[i]==lento::groups[i].enabled);
    for(size_t i=0;i<room.size();++i) assert(room[i]==lento::layers[i].enabled);
    assert(!maps[2] && !maps[3] && maps[0] && maps[1] && maps[4] && maps[5] && maps[6]);
    assert(std::count(room.begin(),room.end(),true)==6);
}
vise_status_t invoke(uint64_t h,vise_native_ctx_v1* c) {
    auto* a=c->args;auto& r=c->returns[0];c->return_count=1;
    switch(h) {
    case 0x6BB683FC651CCE47ULL:assert(c->arg_count==1 && a[0]==0);r=character;break;
    case 0x5729033625EDA6F2ULL:r=cinematic;break;
    case 0xD0D3FDB70A5FEE95ULL:
        assert(c->arg_count==1 && a[0]==0x01612dbb);r=early;break;
    case 0xEF42C48328864646ULL:
    case 0x85651925A68983A5ULL:
    case 0x4BFEB469A5C1A308ULL:{
        assert(c->arg_count==1);
        size_t i=0;while(i<maps.size() && lento::groups[i].hash!=a[0]) ++i;
        assert(i<maps.size());
        if(h==0xEF42C48328864646ULL) {
            if(badQuery) return VISE_ERR_UNAVAILABLE;
            r=maps[i];
        } else {
            assert(!early && !mission && !cinematic && readable);
            if(i==1 && failRequest) return VISE_ERR_UNAVAILABLE;
            maps[i]=(h==0x85651925A68983A5ULL);++writes;
        }
        break;
    }
    case 0xABBC7BD3B2060572ULL:
        assert(c->arg_count==1 && a[0]==0xe2289c634905fbc6ULL);r=45;break;
    case 0xA3B96F8F322C9361ULL:
        assert(c->arg_count==2 && uint32_t(a[0])==bits(-2353.3225f) && a[1]==bits(7.0013f));r=45;break;
    case 0xA6086093FE83E4CEULL:
    case 0x2BA240376BEA9F2DULL:
        assert(c->arg_count==1 && a[0]==45);r=loaded;break;
    case 0xC3D4FD797BAE1782ULL:{
        assert(c->arg_count==3 && a[0]==45 && loaded);
        auto pos=reinterpret_cast<float*>(a[1]);
        pos[0]=-2350.426f;pos[1]=-5530.539f;pos[2]=wrongRoom?3.2f:5.982f;pos[3]=0;
        *reinterpret_cast<uint64_t*>(a[2])=wrongRoom?0x6912ec0fc40d331fULL:0xe2289c634905fbc6ULL;
        break;
    }
    case 0xEDA0A7BDCD7EF35DULL:
    case 0xEE3128C6E8B2F554ULL:
    case 0xF85AE000CC47E5D3ULL:{
        assert(a[0]==45 && loaded && !wrongRoom && !early && !mission && !cinematic && readable);
        size_t i=0;while(i<room.size() && lento::layers[i].hash!=a[1]) ++i;
        assert(i<room.size());
        if(h==0xEDA0A7BDCD7EF35DULL) {
            assert(c->arg_count==2);
            if(badLayer && i==47) return VISE_ERR_UNAVAILABLE;
            r=room[i];
        } else {
            const bool on=h==0xEE3128C6E8B2F554ULL;
            assert(on ? (c->arg_count==4 && a[2]==0 && a[3]==1) : (c->arg_count==3 && a[2]==1));
            room[i]=on;++writes;++roomWrites;
        }
        break;
    }
    default:return VISE_ERR_NOT_FOUND;
    }
    return VISE_OK;
}
}
