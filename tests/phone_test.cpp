#include "../src/host.hpp"
#include <cassert>

static uint64_t mockTime = 10;
#define GetTickCount64() mockTime
#include "../src/phone.hpp"
#undef GetTickCount64

namespace {
constexpr uint32_t tile = 0x4c415012;
constexpr uint64_t iconKey = 0xabcdef0123456789ULL;
uint32_t overlay = 0, target = 50, drawTarget = 7, launch = 0;
unsigned uploads = 0, rendered = 0, released = 0, allocs = 0, frees = 0;
unsigned icons = 0, adds = 0, polls = 0, removes = 0, iconReleases = 0;
bool busy = false, visible = true, held = false, drawFails = false;
bool ignoreBind = false, appExists = false, addBusy = false, iconBusy = false, removeBusy = false;

vise_status_t VISE_CALL invoke(void*, uint64_t hash, vise_native_ctx_v1* c) {
    auto* r = c->returns;
    auto* a = c->args;
    switch (hash) {
    case 0x6471F11FF69D8A77ULL: r[0] = 12; r[1] = 24; break; // player
    case 0xC9C4698B309482AEULL: assert(a[0] == 12 && a[1] == 24); r[0] = 48; break;
    case 0x562E4C2A72A20A2FULL: break; // right hand is empty
    case 0xECDA45FE2912BC38ULL: if (held) { r[0] = 19; r[1] = 29; } break;
    case 0x6DEF2C9A2589560CULL: assert(a[0] == 19 && a[1] == 29); r[0] = 48; break;
    case 0xD1F0E9882BD42914ULL: assert(a[0] == 19 && a[1] == 29); r[0] = 1; break;
    case 0x05DB53CE80F94EE6ULL: r[0] = target; break;
    case 0x8322B5196D98C143ULL: // simulated setter returns 0 even on success
        assert(a[0] == 19 && a[1] == 29);
        if (!ignoreBind) target = uint32_t(a[3]);
        break;
    case 0x1C97BB4B57671734ULL:
        assert(a[0] == 512 && a[1] == 1024 && a[2] == 28);
        ++allocs;
        r[0] = 100;
        break;
    case 0xB349B42239365CDFULL: assert(a[0] == 100 && target != 100); ++frees; break;
    case 0x92C93F43E72CA7D7ULL: r[0] = 7; break;
    case 0xD72A98A81AAF321EULL: drawTarget = uint32_t(a[0]); break;
    case 0x9F47B86CD5A28148ULL:
        assert(c->arg_count == 15 && a[0] && a[1] && a[7] == 255 && a[10] == 255);
        assert(drawTarget == (held ? 100u : 7u));
        ++rendered;
        if (drawFails) return VISE_ERR_INTERNAL;
        break;
    default: assert(false);
    }
    return VISE_OK;
}

void setup(vise_host_api_v1& api) {
    using namespace ks;
    api.invoke_native = invoke;
    api.log = [](void*, vise_log_level_t, vise_str_view_t line) { puts(line.data); };
    host = &api;
    ui.ctx = &api;
    ui.size = sizeof ui;
    ui.version = VISE_GAMEUI_API_VERSION;
    ui.phone_is_open = [](void*, int32_t* out) { *out = visible; return VISE_OK; };
    ui.phone_screen_state = [](void*, vise_gameui_phone_state_v1* s) {
        assert(s->size == sizeof(*s));
        s->home_active = visible;
        s->native_overlay_busy = overlay != 0;
        s->overlay_token = overlay;
        return VISE_OK;
    };
    ui.phone_overlay_set = [](void*, uint32_t token, int32_t flag, const char* label) {
        assert(token == tile);
        if (flag) { assert(!overlay && strcmp(label, "Keyside") == 0); overlay = token; }
        else if (token == overlay) overlay = 0;
        else return VISE_ERR_NOT_FOUND;
        return VISE_OK;
    };
    ui.phone_app_add = [](void*, const char* name, const char* label, uint64_t key, uint32_t* id) {
        assert(!appExists && strcmp(name, "keyside_homes") == 0 && strcmp(label, "Keyside") == 0);
        assert(key == iconKey);
        ++adds;
        if (addBusy) return VISE_ERR_UNAVAILABLE;
        *id = tile;
        appExists = true;
        return visible ? VISE_OK : VISE_ERR_UNAVAILABLE;
    };
    ui.phone_app_poll = [](void*, uint32_t id, uint32_t* out) {
        assert(id == tile);
        ++polls;
        if (!appExists) return VISE_ERR_NOT_FOUND;
        *out = launch;
        launch = 0;
        return VISE_OK;
    };
    ui.phone_app_remove = [](void*, uint32_t id) {
        assert(id == tile && overlay != tile && appExists);
        if (removeBusy) return VISE_ERR_UNAVAILABLE;
        ++removes;
        appExists = false;
        return VISE_OK;
    };
    ui.picture_rgba = [](void*, const char* id, uint32_t w, uint32_t h,
                         const uint8_t* rgba, size_t bytes, uint64_t* key) {
        if (strcmp(id, "keyside_home_icon") == 0) {
            assert(w == 256 && h == 256 && bytes == 256*256*4 && rgba);
            ++icons;
            if (iconBusy) return VISE_ERR_UNAVAILABLE;
            *key = iconKey;
            return VISE_OK;
        }
        assert(w == 512 && h == 1024 && bytes == w * h * 4 && rgba);
        ++uploads;
        *key = id[strlen(id) - 1];
        return VISE_OK;
    };
    ui.picture_release = [](void*, uint64_t key) {
        assert(key);
        if (busy) return VISE_ERR_UNAVAILABLE;
        if (key == iconKey) {
            assert(!appExists);
            ++iconReleases;
        } else ++released;
        return VISE_OK;
    };
}
} // namespace

int main() {
    vise_host_api_v1 api{};
    setup(api);
    ks::Phone ph;
    static uint8_t frame[512 * 1024 * 4];
    static uint8_t icon[256 * 256 * 4];
    auto launchApp = [&] {
        launch = tile;
        return ph.pollLaunch(icon) && ph.open();
    };
    // A closed phone can queue the tile with a nonzero id. Retry failures
    // without an id, caching the icon and throttling retries.
    visible = false;
    assert(!ph.open() && !ph.pollLaunch(nullptr) && !icons);
    iconBusy = true;
    assert(!ph.pollLaunch(icon) && !ph.pollLaunch(icon) && icons == 1 && !adds);
    mockTime += 1000;
    iconBusy = false;
    addBusy = true;
    assert(!ph.pollLaunch(icon) && !ph.pollLaunch(icon) && icons == 2 && adds == 1);
    mockTime += 1000;
    addBusy = false;
    assert(!ph.pollLaunch(icon) && !ph.pollLaunch(icon) && appExists && adds == 2);
    assert(icons == 2 && polls == 2 && !ph.open());
    assert(!launchApp() && !ph.open());
    visible = true;
    launch = tile + 1;
    assert(!ph.pollLaunch(icon) && !ph.open());
    launch = tile;
    assert(ph.pollLaunch(icon) && !ph.pollLaunch(icon) && !ph.open());
    overlay = 8;
    assert(!launchApp() && overlay == 8);
    overlay = 0;
    assert(!ph.open() && launchApp() && ph.alive() && overlay == tile);
    launch = tile;
    assert(!ph.pollLaunch(icon) && !launch && !ph.open() && ph.alive());

    // A repeated revision is drawn twice but uploaded only once.
    assert(ph.present(frame, 0) && ph.present(frame, 0));
    assert(uploads == 1 && rendered == 2 && allocs == 0);
    held = true;
    for (int i = 0; i < 4; ++i) assert(ph.present(frame, 1));
    assert(uploads == 2 && rendered == 6 && allocs == 1 && drawTarget == 7 && target == 100);
    ph.close();
    assert(!ph.alive() && target == 50 && !overlay);
    target = 100; // The last swap completes a frame after closing.
    ph.idle();
    assert(target == 50 && !frees && !released);

    // Quick reopen reuses the target. A later foreign owner must survive close.
    assert(!ph.open() && launchApp());
    for (int i = 0; i < 3; ++i) assert(ph.present(frame, 1));
    assert(uploads == 3 && target == 100 && allocs == 1);
    overlay = 11;
    target = 201;
    assert(!ph.alive() && !ph.present(frame, 2));
    ph.close();
    assert(overlay == 11 && target == 201);
    busy = true;
    mockTime += 500;
    ph.idle();
    assert(frees == 1 && !released);
    mockTime += 101;
    busy = false;
    ph.idle();
    assert(released == 3);

    // Recover after the host drops our registration. Restore the script
    // destination even if a native fails midway through a frame.
    overlay = 0;
    assert(icons == 2 && adds == 2 && iconReleases == 0);
    appExists = false;
    assert(!ph.pollLaunch(icon) && iconReleases == 1 && !removes);
    mockTime += 1000;
    assert(launchApp() && icons == 3 && adds == 3);
    drawFails = true;
    assert(!ph.present(frame, 1) && drawTarget == 7);
    ph.close();
    drawFails = false;
    assert(launchApp());
    ignoreBind = true;
    for (int i = 0; i < 5; ++i) assert(ph.present(frame, 2));
    assert(!ph.present(frame, 2));
    visible = false;
    assert(!ph.alive());
    removeBusy = true;
    ph.shutdown();
    assert(!overlay && appExists && !removes && iconReleases == 1);
    removeBusy = false;
    mockTime += 600;
    ph.shutdown();
    ph.shutdown();
    assert(!appExists && removes == 1 && iconReleases == 2 && frees == 2);
    puts("Keyside phone tests passed");
}
