#pragma once
#include "host.hpp"
#include <Xinput.h>
#pragma comment(lib, "xinput9_1_0.lib")
#pragma comment(lib, "user32.lib")

namespace ks {
struct Keys {
    bool up=false, down=false, left=false, right=false, select=false, back=false;
    bool exit=false, hotels=false, selectHeld=false, backHeld=false, exitHeld=false;
    bool foreground=false, pad=false;
};

namespace input_detail {
// Merge keyboard and pad representations before detecting edges. A device can
// appear in both XInput and SDL, and some bindings echo the keyboard on a pad.
constexpr unsigned up = XINPUT_GAMEPAD_DPAD_UP, down = XINPUT_GAMEPAD_DPAD_DOWN;
constexpr unsigned left = XINPUT_GAMEPAD_DPAD_LEFT, right = XINPUT_GAMEPAD_DPAD_RIGHT;
constexpr unsigned accept = XINPUT_GAMEPAD_A, cancel = XINPUT_GAMEPAD_B;
constexpr unsigned closeApp = XINPUT_GAMEPAD_BACK, lodging = 1u << 16;
constexpr unsigned padMask = up | down | left | right | accept | cancel | closeApp;

inline unsigned keyboard() {
    const auto pressed = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
    unsigned bits = 0;
    if (pressed(VK_UP)) bits |= up;
    if (pressed(VK_DOWN)) bits |= down;
    if (pressed(VK_LEFT)) bits |= left;
    if (pressed(VK_RIGHT)) bits |= right;
    if (pressed(VK_RETURN)) bits |= accept;
    if (pressed(VK_BACK) || pressed('R')) bits |= cancel;
    if (pressed(VK_ESCAPE)) bits |= closeApp;
    if (pressed('J')) bits |= lodging;
    return bits;
}

// SDL3 belongs to the game. Cache only joystick IDs across ticks. Never open,
// close or remap a controller, pump events, or keep a handle past the lock.
class SdlPads {
    void (*lock)() = nullptr;
    void (*unlock)() = nullptr;
    uint32_t* (*list)(int*) = nullptr;
    void (*release)(void*) = nullptr;
    void* (*find)(uint32_t) = nullptr;
    bool (*button)(void*, int) = nullptr;
    std::array<uint32_t, 4> ids{};
    uint64_t retryAt = 0;

    bool load() {
        const auto dll = GetModuleHandleW(L"SDL3.dll");
        if (!dll) return false;
        lock = reinterpret_cast<decltype(lock)>(GetProcAddress(dll, "SDL_LockJoysticks"));
        unlock = reinterpret_cast<decltype(unlock)>(GetProcAddress(dll, "SDL_UnlockJoysticks"));
        list = reinterpret_cast<decltype(list)>(GetProcAddress(dll, "SDL_GetGamepads"));
        release = reinterpret_cast<decltype(release)>(GetProcAddress(dll, "SDL_free"));
        find = reinterpret_cast<decltype(find)>(GetProcAddress(dll, "SDL_GetGamepadFromID"));
        button = reinterpret_cast<decltype(button)>(GetProcAddress(dll, "SDL_GetGamepadButton"));
        return lock && unlock && list && release && find && button;
    }
public:
    unsigned read(uint64_t now) {
        const bool scan = now >= retryAt;
        if (scan) {
            retryAt = now + 750;
            ids.fill(0);
            if (!load()) return 0;
        } else if (!ids.front()) return 0;

        lock();
        if (scan) {
            int count = 0;
            if (auto all = list(&count)) {
                size_t used = 0;
                for (int i = 0; i < count && used < ids.size(); ++i)
                    if (find(all[i])) ids[used++] = all[i];
                release(all);
            }
        }
        unsigned bits = 0;
        for (auto id : ids) {
            if (!id) break;
            void* pad = find(id);
            if (!pad) continue;
            if (button(pad, 0)) bits |= accept;
            if (button(pad, 1)) bits |= cancel;
            if (button(pad, 4)) bits |= closeApp;
            if (button(pad, 11)) bits |= up;
            if (button(pad, 12)) bits |= down;
            if (button(pad, 13)) bits |= left;
            if (button(pad, 14)) bits |= right;
        }
        unlock();
        return bits;
    }
};

// Read the phone and menu Back actions *before* this tick disables input.
// This covers pads mapped by the game but absent from SDL and XInput.
constexpr uint32_t backActions[]={0xDD833287,0x308588E6,0x22A3B800,0x156F7119};
inline bool mappedBack() {
    if (!host || !host->invoke_native) return false;
    for (uint32_t group : {0u,2u}) for (uint32_t action : backActions) {
        vise_native_ctx_v1 c{};
        c.size=sizeof c;
        c.arg_count=2;
        c.args[0]=group;
        c.args[1]=action;
        if(host->invoke_native(host->ctx,0x6A8DA5B50C5DE432ULL,&c)==VISE_OK &&
           c.return_count && uint32_t(c.returns[0])==1) return true;
    }
    return false;
}

// PAD::DISABLE_CONTROL_ACTION lasts one frame. On the handset we also
// need the frontend group (2), as in the VISE console and trainer.
template<size_t N>
inline void suppress(const uint32_t (&controls)[N],uint32_t group=0) {
    if (!host || !host->invoke_native) return;
    for (const auto action : controls) {
        vise_native_ctx_v1 args{};
        args.size = sizeof args;
        args.arg_count = 3;
        args.args[0] = group;
        args.args[1] = action;
        args.args[2] = 1;
        if (host->invoke_native(host->ctx, 0xF863094301664992ULL, &args) != VISE_OK) {
            static bool warned = false;
            if (!warned) log("Input capture unavailable on this tick");
            warned = true;
            break;
        }
    }
}
inline void suppressPause() {
    static constexpr uint32_t pause[]={0xD82E0BD2,0x4A903C11}; // Pause and alternate pause.
    suppress(pause);
    suppress(pause,2);
}
inline void suppressBack() {
    suppress(backActions);
    suppress(backActions,2);
}
inline void suppressView() {
    static constexpr uint32_t camera[]={0x7F8D09B8}; // Next camera.
    suppress(camera);
    suppress(camera,2);
}
} // namespace input_detail

class Input {
    input_detail::SdlPads sdl;
    std::array<uint64_t, XUSER_MAX_COUNT> retryAt{};
    std::array<uint64_t, 4> repeatAt{};
    uint64_t lastTick = 0;
    unsigned previous = 0, suppressed = 0;
    bool focused = false, lastPad = false;

    unsigned controller(uint64_t now) {
        unsigned bits = sdl.read(now);
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
            if (now < retryAt[slot]) continue;
            XINPUT_STATE state{};
            if (XInputGetState(slot, &state) == ERROR_SUCCESS)
                bits |= state.Gamepad.wButtons & input_detail::padMask;
            else
                retryAt[slot] = now + 500;
        }
        return bits;
    }

public:
    Keys poll(bool readBack) {
        using namespace input_detail;
        Keys result{};
        result.pad = lastPad;
        DWORD pid = 0;
        const HWND front = GetForegroundWindow();
        if (front) GetWindowThreadProcessId(front, &pid);
        if (pid != GetCurrentProcessId()) {
            focused = false;
            return result;
        }

        const uint64_t now = GetTickCount64();
        const unsigned kb = keyboard();
        unsigned pad = controller(now);
        return sample(now,kb,pad,readBack);
    }

    Keys sample(uint64_t now,unsigned kb,unsigned pad,bool readBack=false) {
        using namespace input_detail;
        Keys result{};
        if (readBack && !((kb | pad) & (cancel|closeApp)) && mappedBack()) pad |= cancel;
        const unsigned raw=kb | (pad & padMask);
        result.foreground = true;
        result.backHeld = (raw & cancel)!=0;
        result.exitHeld = (raw & closeApp)!=0;
        result.selectHeld = (raw & accept)!=0;
        // Alt-tab and suspended ticks can hide a press. Require release of
        // buttons already down on the first sample, including the D-pad.
        if (!focused || now - lastTick > 750) suppressed = raw;
        focused = true;
        lastTick = now;
        suppressed &= raw;
        const unsigned current = raw & ~suppressed;
        unsigned edges = current & ~previous;
        previous = current;
        if (edges) lastPad = (edges & kb) == 0;
        result.pad = lastPad;

        constexpr unsigned arrows[] = {up, down, left, right};
        for (size_t i = 0; i < std::size(arrows); ++i) {
            const auto bit = arrows[i];
            if (edges & bit) repeatAt[i] = now + 370;
            else if ((current & bit) && now >= repeatAt[i]) {
                edges |= bit;
                repeatAt[i] = now + 105;
            }
        }
        result.up = (edges & up) != 0;
        result.down = (edges & down) != 0;
        result.left = (edges & left) != 0;
        result.right = (edges & right) != 0;
        result.select = (edges & accept) != 0;
        result.back = (edges & cancel) != 0;
        result.exit = (edges & closeApp) != 0;
        result.hotels = (edges & lodging) != 0;
        return result;
    }
};

inline void blockInputs(bool world) {
    // Game menu, script pad and frontend aliases, then the cellphone actions.
    static constexpr uint32_t phone[] = {
        0x911CB09E, 0x0DC15ADD, 0x6319DB71, 0x4403F97F, 0xB1DA5574, 0x05CA7C52,
        0xAD7FCC5B, 0x1AF81D9E, 0xA65EBAB4, 0x65F9EC5B, 0x82A9B758, 0xDEB34313,
        0x43DBF61F, 0x37933367, 0xC7B5340A,
        0xD596CFB0, 0x771D6E13, 0x7C0162C0, 0x4CF871D0,
        0xD2EE3B1E, 0x82196002, 0x3ABBE990, 0xD25EFDCD, 0xDC264018,
        0xD2C28BB4, 0xBE354011, 0xCB4E1798, 0x47CD0F3B,
        0xCEFD9220, 0xFEFAB9B4, // Enter/exit vehicle also dismisses the phone.
    };
    input_detail::suppressPause();
    input_detail::suppressBack();
    if (!world) input_detail::suppressView();
    input_detail::suppress(phone);
    if (!world) return;
    static constexpr uint32_t gameplay[] = {
        0xD9D0E1C0, 0x8FFC75D6, 0xDB096B85, 0x06052D11, // Jump, sprint, duck, dive.
        0x07CE1E61, 0xF84FA74F, 0xE30CD707, 0xB2F377E8, // Attack, aim, reload, melee.
        0x215BD5F2, 0x72C288E6, 0x9469BE68, 0xAC4BD4F1, // Melee variants, draw, wheel.
        0xB73BCA77, 0xF19BE385, 0xF6BB7378, 0x424BD2D2, // Context and interact.
        0x0F39B3D4, 0x972F8D1E, 0x580C4473, 0xCEE12B50, // Radar, character wheel, specials.
        0x63A0D258, 0x65D24C98, 0xF4330038, 0xD7CAFCEF, // Horn, handbrake, attack, aim.
        0x4D8FB4C1, 0xFDA83190, // Walking axes.
    };
    input_detail::suppress(gameplay);
}
} // namespace ks
