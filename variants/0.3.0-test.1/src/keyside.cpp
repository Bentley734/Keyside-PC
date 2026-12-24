#include "session.hpp"
#include <memory>
#include <filesystem>

namespace ks {
namespace {
using Fetch=int(VISE_CALL*)(void*,uint32_t);
struct Runtime {
    Input input;
    Hud hud;
    Session game;
    vise_handle_t tickHandle{},hudHandle{};
    ULONG_PTR graphics=0;
    bool bound=false,failed=false;
    uint64_t retry=0;

    bool bind(uint64_t now) {
        if(now<retry) return false;
        retry=now+1000;
        HMODULE core=GetModuleHandleW(L"vise_core.dll");
        if(!core) return false;
        auto fetch=reinterpret_cast<Fetch>(GetProcAddress(core,"vise_core_get_gameui_api"));
        vise_target_image_info_v1 image{};
        image.size=sizeof image;
        if(!fetch || host->target_image(host->ctx,&image)!=VISE_OK) return false;
        if(!image.build.data || std::string_view(image.build.data,image.build.len)!="1.0.2.1") {
            failed=true; log("Unsupported game build. Keyside will stay inactive."); return false;
        }
        vise_gameui_api_v1 bridge{};
        if(!fetch(&bridge,sizeof bridge) || !bridge.available || !bridge.ctx) return false;
        if(bridge.version!=VISE_GAMEUI_API_VERSION ||
           bridge.size<offsetof(vise_gameui_api_v1,phone_overlay_set)+sizeof bridge.phone_overlay_set ||
           !bridge.phone_app_add || !bridge.phone_app_poll || !bridge.phone_app_remove ||
           !bridge.phone_is_open || !bridge.phone_screen_state ||
           !bridge.phone_overlay_set || !bridge.save_data_get || !bridge.save_data_set ||
           !bridge.prompt_show || !bridge.prompt_pressed || !bridge.prompt_hide ||
           !bridge.picture_rgba || !bridge.picture_release) {
            failed=true; log("VISE phone, saves or prompts unavailable. Check the VISE build."); return false;
        }
        wchar_t path[32768];
        auto len=GetModuleFileNameW(core,path,DWORD(std::size(path)));
        if(!len || len>=std::size(path)) return false;
        const auto root=std::filesystem::path(path).parent_path();
        ui=bridge;
        game.init(root.wstring());
        bound=true;
        log("Ready. Key Lento $1 test build. Open Keyside on iFruit to browse homes.");
        return true;
    }
    ~Runtime() {
        if(bound) game.stop();
        if(graphics) Gdiplus::GdiplusShutdown(graphics);
    }
};
std::unique_ptr<Runtime> runtime;

void VISE_CALL onHud(void* ctx,const vise_draw_api_v1* draw) noexcept {
    if(!ctx || !draw) return;
    try { static_cast<Runtime*>(ctx)->hud.draw(*draw); } catch(...) {}
}
void VISE_CALL tick(void* ctx,double) noexcept {
    auto& r=*static_cast<Runtime*>(ctx);
    if(r.failed) return;
    try {
        auto time=GetTickCount64();
        if(!r.bound && !r.bind(time)) return;
        int32_t menu=0;
        if(host->is_menu_open) host->is_menu_open(host->ctx,&menu);
        r.game.step(time,r.input.poll(r.game.readBack()),r.hud,menu!=0);
    } catch(...) {
        r.failed=true;
        log("Stopped after a runtime error.");
        try { if(r.bound) r.game.stop(); } catch(...) {}
    }
}
}
}

#define KS_VIEW(literal) {literal,sizeof(literal)-1u}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info) {
    using namespace ks;
    if(!info || !vise_host_compatible(api) || !api->invoke_native || !api->register_tick ||
       !api->register_hud || !api->unregister_tick || !api->unregister_hud || !api->target_image)
        return VISE_ERR_ABI_MISMATCH;
    if(runtime) return VISE_ERR_ALREADY_REGISTERED;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,KS_VIEW("Keyside"),KS_VIEW("0.3.0-test.1"),KS_VIEW("Keyside")};
    host=api;
    try {
        auto next=std::make_unique<Runtime>();
        Gdiplus::GdiplusStartupInput gd;
        if(Gdiplus::GdiplusStartup(&next->graphics,&gd,nullptr)!=Gdiplus::Ok) return VISE_ERR_INTERNAL;
        auto rc=api->register_hud(api->ctx,onHud,next.get(),&next->hudHandle);
        if(rc!=VISE_OK){log("HUD unavailable. Check enable_overlay in vise.ini.");return rc;}
        rc=api->register_tick(api->ctx,tick,next.get(),&next->tickHandle);
        if(rc!=VISE_OK){api->unregister_hud(api->ctx,next->hudHandle);return rc;}
        runtime=std::move(next);
        return VISE_OK;
    } catch(...) {return VISE_ERR_INTERNAL;}
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api) {
    using namespace ks;
    if(!runtime || api!=host) return;
    api->unregister_tick(api->ctx,runtime->tickHandle);
    api->unregister_hud(api->ctx,runtime->hudHandle);
    runtime.reset();
    ui={}; host=nullptr;
}
