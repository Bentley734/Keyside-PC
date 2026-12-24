#pragma once

#include "host.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace ks {

// Scarlett 1.0.2.1, VISE native ABI. Call these from a script tick only.
namespace world_detail {
using Args = std::initializer_list<uint64_t>;

inline uint32_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}

inline float real(uint32_t u) {
    float f;
    std::memcpy(&f, &u, sizeof f);
    return f;
}

inline bool finite(Vec p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

// Check return widths too. A failed predicate must never pass as a safe zero.
inline bool call(uint64_t hash, Args args, uint64_t* first = nullptr, uint64_t* second = nullptr) {
    if (!host || !host->invoke_native || args.size() > VISE_NATIVE_MAX_ARGS) return false;
    vise_native_ctx_v1 c{};
    c.size = sizeof c;
    for (auto a : args) c.args[c.arg_count++] = a;
    if (host->invoke_native(host->ctx, hash, &c) != VISE_OK ||
        c.return_count < (second ? 2u : first ? 1u : 0u)) return false;
    if (first) *first = c.returns[0];
    if (second) *second = c.returns[1];
    return true;
}

inline bool equals(uint64_t hash, Args args, uint32_t expected) {
    uint64_t result;
    return call(hash, args, &result) && uint32_t(result) == expected;
}

// Vec3 is a packed XY pair and Z in the low half of the second cell.
inline bool readVec(uint64_t hash, Args args, Vec& out) {
    uint64_t xy, z;
    if (!call(hash, args, &xy, &z)) return false;
    out = {real(uint32_t(xy)), real(uint32_t(xy >> 32)), real(uint32_t(z))};
    return finite(out);
}

inline bool refillFocus(Ped p) {
    constexpr uint64_t enabled = 0xA062B76B21937A68ULL; // IS_SPECIAL_ABILITY_ENABLED
    constexpr uint64_t meter = 0xCB46515410D66217ULL;   // _GET_PLAYER_SPECIAL_ABILITY_METER
    constexpr uint64_t charge = 0x8C63A2329E25363CULL;  // _CHANGE_PED_SPECIAL_ABILITY_METER
    const Args slot{p.lo, p.hi, 0};
    uint64_t value;
    if (!call(enabled, slot, &value)) return false;
    if (!uint32_t(value)) return true; // Leave a locked ability locked.
    if (!call(meter, slot, &value)) return false;
    float level = real(uint32_t(value));
    if (!std::isfinite(level) || level < 0.f) return false;
    // VISE's protagonist_stats helper limits retries because each gain is capped.
    for (int i = 0; i < 8 && level < 99.9f; ++i) {
        if (!call(charge, {p.lo, p.hi, 0, bits(100.f), 1, 0}) ||
            !call(meter, slot, &value)) return false;
        const float after = real(uint32_t(value));
        if (!std::isfinite(after) || after <= level + .01f) break;
        level = after;
    }
    return level >= 99.9f;
}
} // namespace world_detail

inline bool freeRoam(Ped& ped, Vec& pos, bool requireOnFoot, bool allowWanted=false) {
    using world_detail::equals;
    ped = {};
    pos = {};
    Ped p{};
    if (!world_detail::call(0x6471F11FF69D8A77ULL, {}, &p.lo, &p.hi) || // PLAYER_PED_ID
        !(p.lo || p.hi)) return false;
    const world_detail::Args who{p.lo, p.hi};
    if (!equals(0xD1F0E9882BD42914ULL, who, 1) || // DOES_ENTITY_EXIST
        !equals(0x5649534553544F02ULL, {}, 0) ||  // VISE::_IS_MISSION_ACTIVE
        !equals(0x5729033625EDA6F2ULL, {}, 0) ||  // _IS_CUTSCENE_PLAYING
        !equals(0xAD6886E212DF34E0ULL, {}, 0) ||  // IS_PLAYER_SWITCH_IN_PROGRESS
        !equals(0x0430B50DC8065BD9ULL, {}, 1) ||  // IS_SCREEN_FADED_IN
        !equals(0x18AFB44582A4E077ULL, who, 0) || // IS_ENTITY_DEAD
        !equals(0x7736AFC7CCE82124ULL, {p.lo, p.hi, 0}, 0) || // IS_PED_DEAD_OR_DYING
        !equals(0x9C3A7C8B37E7C516ULL, {p.lo, p.hi, 0}, 0) || // IS_PLAYER_BEING_ARRESTED
        (!allowWanted && !equals(0xF6740262543ACD06ULL, who, 0)) || // GET_PLAYER_WANTED_LEVEL
        !equals(0x31DA83C1E4283C8EULL, who, 0) || // IS_ENTITY_ON_FIRE
        !equals(0xA7E3A4AAB81B1688ULL, who, 0) || // IS_PED_RAGDOLL
        !equals(0x0E3B205C046D5EFDULL, who, 0) || // IS_PED_FALLING
        !equals(0xED6A4B3D621CD89CULL, who, 0) || // IS_PED_SWIMMING
        !equals(0x32F80E5ECB9E97D7ULL, who, 0)) return false; // IS_PED_SHOOTING
    if (requireOnFoot &&
        (!equals(0x4C80A64DFE011982ULL, who, 1) || // IS_PED_ON_FOOT
         !equals(0xE2DA35F466854298ULL, {p.lo, p.hi, 1, 0, 0}, 0))) return false; // in/entering a car
    Vec here{};
    if (!world_detail::readVec(0x6C660BB25792A0F9ULL, {p.lo, p.hi, 1}, here) ||
        (here.x == 0 && here.y == 0 && here.z == 0)) return false;
    ped = p;
    pos = here;
    return true;
}

inline bool availableOnFoot(Ped& p,Vec& pos) {
    // phone_is_open describes the home grid. A call or a stock app can hide
    // that grid while the handset is still consuming the select button.
    return freeRoam(p,pos,true) &&
           world_detail::equals(0x7D0DA88AD501AD08ULL,{p.lo,p.hi,0},0);
}

inline bool advance(int hours) {
    constexpr uint64_t seconds = 0xED1BC94D87027417ULL; // CLOCK::_GET_SECONDS_SINCE_BASE_YEAR
    constexpr uint64_t add = 0x88FE2CC95483DAE3ULL;     // CLOCK::ADD_TO_CLOCK_TIME
    uint64_t before, after;
    if (hours < 1 || hours > 24 || !world_detail::call(seconds, {}, &before) ||
        !world_detail::call(add, {uint32_t(hours), 0, 0}) ||
        !world_detail::call(seconds, {}, &after)) return false;
    // Keep the date change at midnight and allow one second of clock rounding.
    const uint32_t elapsed = uint32_t(after) - uint32_t(before);
    const uint32_t requested = uint32_t(hours) * 3600u;
    return elapsed >= requested - 1 && elapsed <= requested + 1;
}

inline bool refill(Ped ped) {
    using world_detail::call;
    const world_detail::Args who{ped.lo, ped.hi};
    uint64_t current, maximum;
    if (!(ped.lo || ped.hi) ||
        !world_detail::equals(0xD1F0E9882BD42914ULL, who, 1) ||
        !world_detail::equals(0x7736AFC7CCE82124ULL, {ped.lo, ped.hi, 0}, 0) ||
        !call(0x158C3F087DC97878ULL, who, &current) ||  // GET_ENTITY_HEALTH
        !call(0x17CDB10CB8FF5BE9ULL, who, &maximum) ||  // GET_PED_MAX_HEALTH
        int32_t(current) <= 0 || int32_t(maximum) <= 0) return false;
    // SET_ENTITY_HEALTH takes a second, empty entity as the source (7 cells).
    if (int32_t(current) < int32_t(maximum) &&
        !call(0x742054EA53D89812ULL, {ped.lo, ped.hi, uint32_t(maximum), 0, 0, 0, 0})) return false;
    return call(0x76405DE098A97F2FULL, {ped.lo, ped.hi, world_detail::bits(1.f)}) && // _RESTORE_PED_STAMINA
           world_detail::refillFocus(ped);
}

inline bool waypoint(Vec pos) {
    // HUD::_SET_NEW_WAYPOINT_AT_COORD takes three separate floats, unlike blips.
    using world_detail::bits;
    return world_detail::finite(pos) &&
           world_detail::call(0x43D5F41AED047FF0ULL, {bits(pos.x), bits(pos.y), bits(pos.z), 0});
}

class Pins {
    struct Pin {
        std::string key;
        Vec pos;
        uint32_t blip = 0;
        uint32_t label = 0;
        bool removing = false;
    };
    std::vector<Pin> pins;
    uint32_t styles[2]{};

    uint32_t style(bool hotel) {
        constexpr uint32_t safehouse = 0xFA79D23Fu;
        auto& id = styles[hotel ? 1 : 0];
        if (id) return id;
        if (ui.size < offsetof(vise_gameui_api_v1, map_style_remove) + sizeof ui.map_style_remove ||
            !ui.map_style_add || !ui.map_style_remove) return safehouse;
        vise_gameui_map_style_v1 spec{};
        spec.size = sizeof spec;
        spec.flags = VISE_GAMEUI_MAP_STYLE_SPRITE_COLOR | VISE_GAMEUI_MAP_STYLE_FRAME_COLOR;
        spec.name = hotel ? "Keyside.Lodging" : "Keyside.Owned";
        spec.parent_style = safehouse;
        spec.sprite_color = hotel ? 0xFFCF38u : 0x25E2BEu;
        spec.frame_color = 0x132534u;
        uint32_t created = 0;
        if (ui.map_style_add(ui.ctx, &spec, &created) == VISE_OK && created) id = created;
        return id ? id : safehouse;
    }

    static void releaseLabel(Pin& pin) {
        if (pin.label && ui.text_key_release) ui.text_key_release(ui.ctx, pin.label);
        pin.label = 0;
    }

    static bool eraseBlip(const Pin& pin) {
        // A save load can reassign a handle to a different location.
        Vec v{};
        if (world_detail::readVec(0x684259FCDFE3CE68ULL, {pin.blip}, v) &&
            (v.x != 0 || v.y != 0 || v.z != 0) && !within(v, pin.pos, 1.f, 2.f)) return true;
        // MAP::REMOVE_BLIP takes an i32 pointer. Only the owning game script can
        // zero the handle. VISE may run this tick under another game script.
        int32_t id = int32_t(pin.blip);
        if (world_detail::call(0xB8555AB50D3C3625ULL, {reinterpret_cast<uintptr_t>(&id)}) && !id)
            return true;
        return world_detail::readVec(0x684259FCDFE3CE68ULL, {pin.blip}, v) && // GET_BLIP_COORDS
               v.x == 0 && v.y == 0 && v.z == 0;
    }

public:
    void add(const char* uniqueId, const char* name, Vec pos, bool isHotel) {
        using world_detail::bits;
        if (!uniqueId || !*uniqueId || !world_detail::finite(pos)) return;
        for (auto it=pins.begin();it!=pins.end();++it) {
            auto& pin=*it;
            if (pin.key != uniqueId) continue;
            if (within(pos, pin.pos, .01f, .01f)) {
                uint64_t exists=0;
                if (!world_detail::call(0xBF7F4C4E327D05E8ULL,{pin.blip},&exists)) return;
                Vec check{};
                if (uint32_t(exists) && (!world_detail::readVec(0x684259FCDFE3CE68ULL,
                    {pin.blip},check) || within(check,pos,1.f,2.f))) {
                    pin.removing = false;
                    return;
                }
                // The game dropped the pin or recycled its handle.
                releaseLabel(pin);
                pins.erase(it);
                break;
            }
            // A relocated front desk may have its old blip pending removal.
            pin.key.clear();
            pin.removing = true;
            break;
        }
        pins.push_back({uniqueId, pos});
        auto& pin = pins.back();
        const uint64_t xy = bits(pos.x) | (uint64_t(bits(pos.y)) << 32);
        uint64_t id;
        if (!world_detail::call(0x09692FFDAAB262ACULL, {style(isHotel), xy, bits(pos.z)}, &id) ||
            !uint32_t(id)) {
            pins.pop_back();
            return;
        }
        pin.blip = uint32_t(id);
        if (name && *name && ui.size >= offsetof(vise_gameui_api_v1, text_key_release) +
                                            sizeof ui.text_key_release &&
            ui.text_key && ui.text_key_release) {
            uint32_t label = 0;
            if (ui.text_key(ui.ctx, name, &label) == VISE_OK) {
                pin.label = label;
                if (!world_detail::call(0xDDBB343E2839E45EULL, {pin.blip, label})) // _BLIP_SET_TEXT_BY_HASH
                    releaseLabel(pin);
            }
        }
    }

    void remove(const char* uniqueId) {
        if (!uniqueId) return;
        for (auto& pin : pins) {
            if (pin.key == uniqueId) pin.removing = true;
        }
        tick();
    }

    void tick() {
        for (auto it = pins.begin(); it != pins.end();) {
            if (it->removing && eraseBlip(*it)) {
                releaseLabel(*it);
                it = pins.erase(it);
            } else ++it;
        }
    }

    void clear() {
        for (auto& pin : pins) pin.removing=true;
        tick();
        if (!pins.empty()) return;
        for (auto& id : styles) {
            if (id && ui.map_style_remove) ui.map_style_remove(ui.ctx, id);
            id = 0;
        }
    }
};
} // namespace ks
