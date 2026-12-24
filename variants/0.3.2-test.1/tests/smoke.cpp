#include "host.hpp"
#include <cassert>
static vise_tick_fn tick;
static vise_hud_fn draw;
static void* user;
static int running;
int main() {
    HMODULE dll=LoadLibraryW(L"build\\Keyside.asi");
    assert(dll);
    auto init=reinterpret_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
    auto stop=reinterpret_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
    assert(init && stop);
    vise_plugin_info_v1 plugin{};
    vise_host_api_v1 h{};
    h.size=sizeof h;
    assert(init(&h,&plugin)==VISE_ERR_ABI_MISMATCH);
    h.ctx=&h; h.abi_major=VISE_ABI_MAJOR; h.abi_minor=VISE_ABI_MINOR;
    h.log=[](void*,vise_log_level_t,vise_str_view_t line){puts(line.data);};
    h.target_image=[](void*,vise_target_image_info_v1*){return VISE_ERR_UNAVAILABLE;};
    h.invoke_native=[](void*,uint64_t,vise_native_ctx_v1*){assert(false);return VISE_ERR_UNAVAILABLE;};
    h.register_tick=[](void*,vise_tick_fn cb,void* u,vise_handle_t* token){
        tick=cb;user=u;token->id=1;++running;return VISE_OK;
    };
    h.register_hud=[](void*,vise_hud_fn cb,void* u,vise_handle_t* token){
        draw=cb;user=u;token->id=2;++running;return VISE_OK;
    };
    h.unregister_tick=[](void*,vise_handle_t token){assert(token.id==1);--running;return VISE_OK;};
    h.unregister_hud=[](void*,vise_handle_t token){assert(token.id==2);--running;return VISE_OK;};
    for(int i=0;i<2;++i) {
        assert(init(&h,&plugin)==VISE_OK);
        assert(running==2 && draw && tick && user);
        assert(std::string_view(plugin.name.data,plugin.name.len)=="Keyside");
        assert(std::string_view(plugin.version.data,plugin.version.len)=="0.3.2-test.1");
        assert(init(&h,&plugin)==VISE_ERR_ALREADY_REGISTERED);
        tick(user,0.016);
        vise_draw_api_v1 frame{};
        draw(user,&frame);
        stop(&h);assert(!running);
    }
    assert(FreeLibrary(dll));
    puts("PASS: x64 ASI load, ABI rejection, callbacks, no game fallback, shutdown and reload");
}
