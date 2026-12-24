#pragma once

#include "host.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace ks {

// Run registration, polling and handset rendering on the VISE script tick.
class Phone {
    static constexpr uint32_t iconSize = 256;
    static constexpr uint32_t width = 512, height = 1024;
    static constexpr uint64_t graceMs = 500;
    static constexpr uint64_t playerPed = 0x6471F11FF69D8A77ULL;
    static constexpr uint64_t phoneModel = 0xC9C4698B309482AEULL;
    static constexpr uint64_t entityModel = 0x6DEF2C9A2589560CULL;
    static constexpr uint64_t entityExists = 0xD1F0E9882BD42914ULL;
    static constexpr uint64_t rightHand = 0x562E4C2A72A20A2FULL;
    static constexpr uint64_t leftHand = 0xECDA45FE2912BC38ULL;
    static constexpr uint64_t getTarget = 0x05DB53CE80F94EE6ULL;
    static constexpr uint64_t bindTarget = 0x8322B5196D98C143ULL;
    static constexpr uint64_t allocateTarget = 0x1C97BB4B57671734ULL;
    static constexpr uint64_t freeTarget = 0xB349B42239365CDFULL;
    static constexpr uint64_t defaultTarget = 0x92C93F43E72CA7D7ULL;
    static constexpr uint64_t setTarget = 0xD72A98A81AAF321EULL;
    static constexpr uint64_t drawSprite = 0x9F47B86CD5A28148ULL;

    // Entity handles occupy two slots on Scarlett 1.0.2.1.
    struct Result {
        uint64_t lo = 0, hi = 0;
        bool ok = false;
        uint32_t value() const { return static_cast<uint32_t>(lo); }
        bool positive() const { return ok && value() > 0 && value() <= 0x7FFFFFFFu; }
        bool valid() const { return ok && (lo || hi); }
        bool same(Result b) const { return lo == b.lo && hi == b.hi; }
    };

    static Result call(uint64_t hash, std::initializer_list<uint64_t> args = {}) {
        if (!host || !host->invoke_native || args.size() > VISE_NATIVE_MAX_ARGS) return {};
        vise_native_ctx_v1 ctx{};
        ctx.size = sizeof ctx;
        for (auto arg : args) ctx.args[ctx.arg_count++] = arg;
        if (host->invoke_native(host->ctx, hash, &ctx) != VISE_OK) return {};
        return {ctx.returns[0], ctx.returns[1], true};
    }

    static bool screen(vise_gameui_phone_state_v1& state) {
        // The occupancy functions are at the end of the 0.8.0 table.
        if (ui.size < offsetof(vise_gameui_api_v1, phone_overlay_set) + sizeof ui.phone_overlay_set ||
            !ui.ctx || !ui.phone_screen_state || !ui.phone_overlay_set || !ui.phone_is_open)
            return false;
        int32_t visible = 0;
        state.size = sizeof state;
        return ui.phone_is_open(ui.ctx, &visible) == VISE_OK && visible &&
               ui.phone_screen_state(ui.ctx, &state) == VISE_OK &&
               state.home_active && !state.home_fill_active;
    }

    // VISE's assigned tile ID doubles as our nonzero overlay ownership token.
    uint32_t tile = 0;
    uint64_t iconKey = 0, retryAt = 0;
    bool launchReady = false, warned = false;

    bool retry(const char* stage, vise_status_t reason) {
        if (!warned) {
            char line[128]{};
            std::snprintf(line, sizeof line, "iFruit %s pending (%s). Retrying.",
                          stage, vise_status_name(reason));
            log(line);
            warned = true;
        }
        retryAt = GetTickCount64() + 1000;
        return false;
    }

    bool registerTile(const uint8_t* icon) {
        if (GetTickCount64() < retryAt) return false;
        if (!iconKey) {
            if (!icon) return false;
            uint64_t key = 0;
            const auto rc = ui.picture_rgba(ui.ctx, "keyside_home_icon", iconSize, iconSize,
                                            icon, iconSize * iconSize * 4, &key);
            if (rc != VISE_OK || !key) return retry("icon", rc);
            iconKey = key;
        }
        uint32_t id = 0;
        const auto rc = ui.phone_app_add(ui.ctx, "keyside_homes", "Keyside", iconKey, &id);
        // A closed phone returns UNAVAILABLE *with* an ID when the next
        // grid fill is queued. Re-registering that ID would duplicate work.
        if (!id || (rc != VISE_OK && rc != VISE_ERR_UNAVAILABLE)) return retry("app", rc);
        tile = id;
        warned = false;
        retryAt = 0;
        char line[80]{};
        std::snprintf(line, sizeof line, "Keyside registered on iFruit (0x%08X)", tile);
        log(line);
        return true;
    }

    void releaseIcon() {
        if (!iconKey || !ui.picture_release) return;
        const auto status = ui.picture_release(ui.ctx, iconKey);
        if (status == VISE_OK || status == VISE_ERR_NOT_FOUND) iconKey = 0;
    }

    bool active = false;
    uint64_t retireAt = 0;
    Result device{};
    uint32_t original = 0, target = 0, warmup = 0, unconfirmed = 0;

    static Result handset() {
        const auto ped = call(playerPed);
        if (!ped.valid()) return {};
        const auto model = call(phoneModel, {ped.lo, ped.hi});
        if (!model.value()) return {};
        for (auto hand : {rightHand, leftHand}) {
            const auto object = call(hand, {ped.lo, ped.hi});
            if (object.valid() && call(entityModel, {object.lo, object.hi}).value() == model.value())
                return object;
        }
        return {};
    }

    Result current() const { return call(getTarget, {device.lo, device.hi, 0}); }
    Result bind(uint32_t id) const { return call(bindTarget, {device.lo, device.hi, 0, id}); }

    // Keep the old handle until the game confirms that our render target is
    // detached. Never replace a third party's new target with the old one.
    bool restore() const {
        if (device.valid() && original) {
            const auto exists = call(entityExists, {device.lo, device.hi});
            if (!exists.ok) return false;
            if (exists.value()) {
                auto id = current();
                if (!id.positive()) return false;
                if (id.value() == target) {
                    if (!bind(original).ok) return false;
                    id = current();
                    if (!id.positive() || id.value() == target) return false;
                }
            }
        }
        return true;
    }
    bool detach() {
        if (!restore()) return false;
        original = warmup = unconfirmed = 0;
        device = {};
        return true;
    }

    struct Frame { uint64_t key = 0; uint32_t sprite = 0; };
    // Four reusable keys let queued draws finish without consuming VISE's
    // shared picture slots on every scroll.
    std::array<Frame, 4> frames{};
    unsigned index = 0;
    bool uploaded = false;
    uint64_t lastRevision = 0;
    static uint32_t spriteHash(const char* name) {
        uint32_t hash = 0;
        for (; *name; ++name) {
            hash += static_cast<unsigned char>(*name);
            hash += hash << 10;
            hash ^= hash >> 6;
        }
        hash += hash << 3;
        hash ^= hash >> 11;
        return hash + (hash << 15);
    }

    bool upload(const uint8_t* rgba, uint64_t revision) {
        if (uploaded && revision == lastRevision) return true;
        if (!rgba) return false;
        const unsigned next = (index + 1) % 4;
        char name[32]{};
        std::snprintf(name, sizeof name, "keyside_phone_%u", next);
        uint64_t key = 0;
        auto status = ui.picture_rgba(ui.ctx, name, width, height, rgba, width * height * 4, &key);
        if (status != VISE_OK || !key) {
            log("iFruit screen upload failed");
            return false;
        }
        frames[next] = {key, spriteHash(name)};
        index = next;
        lastRevision = revision;
        uploaded = true;
        return true;
    }

    static uint32_t bits(float f) {
        uint32_t word;
        std::memcpy(&word, &f, sizeof word);
        return word;
    }
    bool draw(float x, float y, float w, float h) const {
        const Frame& frame = frames[index];
        return call(drawSprite, {frame.key, frame.sprite, bits(x), bits(y), bits(w), bits(h),
                                 0, 255, 255, 255, 255, 0, 0, bits(1), bits(1)}).ok;
    }

public:
    // Poll once per tick, including while the app is active. Ignore launches
    // while busy so a press during browsing cannot reopen us after Back.
    bool pollLaunch(const uint8_t* icon) {
        launchReady = false;
        if (ui.size < offsetof(vise_gameui_api_v1, phone_overlay_set) + sizeof ui.phone_overlay_set ||
            !ui.ctx || !ui.phone_app_add || !ui.phone_app_poll || !ui.phone_app_remove ||
            !ui.picture_rgba || !ui.picture_release) return false;
        if (!tile && !registerTile(icon)) return false;
        uint32_t opened = 0;
        const auto rc = ui.phone_app_poll(ui.ctx, tile, &opened);
        if (rc == VISE_ERR_NOT_FOUND) {
            close();
            tile = 0;
            releaseIcon();
            return retry("app registration", rc);
        }
        launchReady = !active && rc == VISE_OK && opened == tile;
        return launchReady;
    }

    bool open() {
        if (!launchReady || active || !tile) return false;
        launchReady = false;
        vise_gameui_phone_state_v1 state{};
        if (!screen(state) || state.native_overlay_busy || !detach() ||
            ui.phone_overlay_set(ui.ctx, tile, 1, "Keyside") != VISE_OK)
            return false;
        active = true;
        uploaded = false;
        retireAt = 0;
        return true;
    }

    bool alive() const {
        vise_gameui_phone_state_v1 state{};
        return active && screen(state) && state.native_overlay_busy && state.overlay_token == tile;
    }

    bool onTile() const {
        vise_gameui_phone_state_v1 state{};
        return !active && tile && screen(state) && !state.native_overlay_busy &&
               state.focused_app_kind==VISE_GAMEUI_PHONE_FOCUS_VISE_APP && state.focused_app_id==tile;
    }

    bool present(const uint8_t* rgba, uint64_t revision) {
        if (!alive() || !upload(rgba, revision)) return false;
        const auto held = handset();
        if (!device.same(held) && !detach()) return false;
        if (!held.valid()) {
            // First-person cameras can hide the prop. Use the calibrated HUD
            // phone area in that view so the controls and listing stay visible.
            float x = 0.775f, y = 0.445f, w = 0.175f, h = 0.485f;
            float rx, ry, rw, rh;
            if (ui.phone_screen_rect && ui.phone_screen_rect(ui.ctx, &rx, &ry, &rw, &rh) == VISE_OK &&
                rx >= 0 && ry >= 0 && rw > 0 && rh > 0 && rx + rw <= 1 && ry + rh <= 1) {
                x = rx; y = ry; w = rw; h = rh;
            }
            return draw(x + w * 0.5f, y + h * 0.5f, w, h);
        }
        device = held;
        if (!target) {
            const auto allocated = call(allocateTarget, {width, height, 28, 0}); // RGBA8
            if (!allocated.positive()) return false;
            target = allocated.value();
        }
        const auto previous = call(defaultTarget);
        if (!previous.ok || !call(setTarget, {target}).ok) return false;
        const bool drawn = draw(0.5f, 0.5f, 1, 1);
        // Always restore the script draw destination, even on sprite failure.
        if (!call(setTarget, {previous.value()}).ok || !drawn) return false;
        if (warmup < 3) ++warmup;
        if (warmup < 3) return true;
        const auto id = current();
        if (!id.positive()) return false;
        if (id.value() == target) {
            unconfirmed = 0;
            return original != 0;
        }
        if (original && id.value() != original) return false;
        original = id.value();
        // Some hosts only reflect an accepted swap in the next tick's
        // target ID. Allow three draws for that, then fail closed.
        if (unconfirmed >= 3) return false;
        const auto result = bind(target);
        if (!result.ok) return false;
        unconfirmed = result.value() == 1 ? 0 : unconfirmed + 1;
        return true;
    }

    void close() {
        launchReady = false;
        if (!active) return;
        active = false;
        // A delayed bind can land a tick after close. Keep the handle and
        // original ID until the final check immediately before deallocation.
        restore();
        if (tile && ui.ctx && ui.phone_overlay_set) ui.phone_overlay_set(ui.ctx, tile, 0, nullptr);
        retireAt = GetTickCount64() + graceMs;
    }

    void idle() {
        if (active || !retireAt) return;
        if (GetTickCount64() < retireAt) {
            restore();
            return;
        }
        if (!detach()) return;
        if (target && !call(freeTarget, {target}).ok) return;
        target = 0;
        if (!ui.ctx || !ui.picture_release) return;
        bool pending = false;
        for (auto& frame : frames) {
            if (!frame.key) continue;
            auto rc = ui.picture_release(ui.ctx, frame.key);
            if (rc == VISE_OK || rc == VISE_ERR_NOT_FOUND) frame = {};
            else pending = true;
        }
        retireAt = pending ? GetTickCount64() + 100 : 0;
    }

    void shutdown() {
        close();
        // The host may already be off the game thread. Leave outstanding
        // draws to host teardown instead of freeing a texture still in use.
        idle();
        if (!ui.ctx) return;
        if (tile && ui.phone_app_remove) {
            const auto rc = ui.phone_app_remove(ui.ctx, tile);
            if (rc == VISE_OK || rc == VISE_ERR_NOT_FOUND) tile = 0;
        }
        // A failed remove can leave the tile on a live grid. Keep its image
        // until another shutdown attempt or the host's own final cleanup.
        if (!tile) releaseIcon();
    }
};

} // namespace ks
