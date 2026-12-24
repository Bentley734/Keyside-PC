#pragma once

#include "host.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <filesystem>
#include <fstream>
#include <locale>
#include <map>
#include <memory>
#include <sstream>

namespace ks {

// Photo IDs in Homestead belong to that installation. Resolve them by
// location, then load only the homes that actually appear on the phone.
class Photos {
    using Image = std::unique_ptr<Gdiplus::Bitmap>;
    using Path = std::filesystem::path;
    struct Entry {
        std::string key;
        Image image;
        bool attempted = false;
    };
    std::array<Entry, homeCount> entries{};
    Path local, homestead;

    static float squared(Vec a, Vec b) {
        const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
        return x*x + y*y + z*z;
    }

    void match() {
        // Homestead keeps Jason's story home outside its public sales table.
        // Setting only the key preserves the usual personal photo priority.
        entries[lentoIndex].key = "ffb7abc1";
        std::ifstream listings(homestead / L"listings.tsv");
        if (!listings) return;
        struct Site { Vec point; bool duplicate = false; };
        std::map<std::string, Site> sites;
        std::string line;
        while (std::getline(listings, line)) {
            if (line.empty() || line.front() == '#') continue;
            std::istringstream row(line);
            row.imbue(std::locale::classic());
            std::string key, type, flags;
            Vec p{};
            if (!(row >> key >> type >> flags >> p.x >> p.y >> p.z) ||
                key.size() != 8 || key.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
                !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
            for (char& c : key) if (c >= 'A' && c <= 'F') c = char(c + ('a' - 'A'));
            auto result = sites.emplace(key, Site{p});
            if (!result.second) result.first->second.duplicate = true;
        }

        // Each picture can belong to only one home. Skip duplicate IDs and
        // ties instead of showing a neighbour's house for an ambiguous match.
        constexpr float limit = 15.f * 15.f;
        std::array<float, homeCount> best{};
        best.fill(limit + 1);
        for (const auto& [key, site] : sites) {
            if (site.duplicate || key == entries[lentoIndex].key) continue;
            size_t index = homeCount;
            float nearest = limit + 1;
            for (size_t i = 0; i < homeCount; ++i) {
                const float d = std::min(squared(homes[i].door, site.point),
                                         squared(homes[i].inside, site.point));
                if (d < nearest) { nearest = d; index = i; }
                else if (d == nearest) index = homeCount;
            }
            if (nearest > limit || index == homeCount || index == lentoIndex) continue;
            if (nearest < best[index]) {
                best[index] = nearest;
                entries[index].key = key;
            } else if (nearest == best[index]) entries[index].key.clear();
        }
    }

    static Image decode(const Path& path) {
        using namespace Gdiplus;
        Bitmap source(path.c_str());
        if (source.GetLastStatus() != Ok) return {};
        const UINT w = source.GetWidth(), h = source.GetHeight();
        if (!w || !h || w > 16384 || h > 16384 || uint64_t(w)*h > 64000000) return {};
        // Draw into a standalone, phone-sized bitmap. GDI+ can otherwise
        // retain an open file handle for the entire lifetime of the cache.
        const double scale = std::min(1., 1024. / std::max(w, h));
        const int dw = std::max(1, int(w * scale + 0.5)), dh = std::max(1, int(h * scale + 0.5));
        auto result = std::make_unique<Bitmap>(dw, dh, PixelFormat32bppPARGB);
        if (!result || result->GetLastStatus() != Ok) return {};
        Graphics pixels(result.get());
        pixels.SetCompositingMode(CompositingModeSourceCopy);
        pixels.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        ImageAttributes edge;
        edge.SetWrapMode(WrapModeTileFlipXY);
        if (pixels.DrawImage(&source, Rect(0, 0, dw, dh), 0, 0, int(w), int(h),
                             UnitPixel, &edge) != Ok) return {};
        return result;
    }

    Image load(size_t index) const {
        const std::string id = homes[index].id;
        for (const char* ext : {".jpg", ".png"})
            if (auto image = decode(local / (id + ext))) return image;
        const auto& key = entries[index].key;
        if (!key.empty()) {
            for (const char* suffix : {"-card.jpg", ".jpg"})
                if (auto image = decode(homestead / L"properties" / (key + suffix))) return image;
        }
        log(("Photo unavailable for " + id + (key.empty() ?
            " (no unique Homestead listing within 15 m)" : " (Homestead " + key + ")")).c_str());
        return {};
    }

public:
    void init(const std::wstring& root) {
        clear();
        if (root.empty()) return;
        local = Path(root) / L"plugins" / L"Keyside" / L"photos";
        homestead = Path(root) / L"mods" / L"Homestead";
        match();
    }

    // Call before GdiplusShutdown.
    void clear() {
        for (auto& entry : entries) entry = {};
        local.clear();
        homestead.clear();
    }

    bool draw(Gdiplus::Graphics& g, const Place& home, int x, int y, int w, int h) {
        using namespace Gdiplus;
        if (local.empty() || !home.id || w <= 0 || h <= 0) return false;
        size_t i = 0;
        while (i < homeCount && std::strcmp(homes[i].id, home.id) != 0) ++i;
        if (i == homeCount) return false;
        auto& entry = entries[i];
        if (!entry.attempted) {
            entry.image = load(i);
            entry.attempted = true;
        }
        if (!entry.image) return false;
        const float iw = float(entry.image->GetWidth()), ih = float(entry.image->GetHeight());
        const float scale = std::max(float(w) / iw, float(h) / ih);
        const float sw = float(w) / scale, sh = float(h) / scale;
        const auto state = g.Save();
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        ImageAttributes edge;
        edge.SetWrapMode(WrapModeTileFlipXY);
        const auto status = g.DrawImage(entry.image.get(), RectF(float(x), float(y), float(w), float(h)),
                                        (iw - sw) / 2, (ih - sh) / 2, sw, sh, UnitPixel, &edge);
        g.Restore(state);
        return status == Ok;
    }
};

} // namespace ks
