// Offline smoke test against a locally extracted Giants cache.
// Run from source root after following GIANTS.md. No game assets are included.
#include "launcher/ui/giants_portal.h"
#include <cassert>
#include <iostream>
#include <filesystem>
#include <cstring>
#include <set>

int main(int argc, char** argv)
{
    const std::filesystem::path cache = argc > 1 ? argv[1] : "private/portal";
    using launcher_ui::GiantsPortal;
    // Retail tags and dedicated special type IDs. Compare rendered pixels,
    // since a different cache file can still carry the wrong skin.
    struct Edition
    {
        int base, type;
        uint16_t variant;
    };
    const Edition editions[] = { { 16, 28, 0 }, { 4, 404, 0 }, { 16, 416, 0 }, { 19, 419, 0 }, { 30, 430, 0 },
        { 0, 0, 0x1C02 }, { 10, 10, 0x1C03 }, { 15, 15, 0x1C03 }, { 18, 18, 0x1C02 }, { 26, 26, 0x1C03 },
        { 100, 100, 0x1403 }, { 102, 102, 0x1602 }, { 103, 103, 0x1402 }, { 105, 105, 0x1402 }, { 106, 106, 0x1603 },
        { 108, 108, 0x1402 }, { 109, 109, 0x1602 }, { 110, 110, 0x1603 }, { 112, 112, 0x1602 } };
    std::set<int> expected;
    for (int i = 0; i <= 32; i++)
        if (i != 28)
            expected.insert(i);
    for (int i = 100; i <= 115; i++)
        expected.insert(i);
    for (const auto& e : editions)
    {
        int id = GiantsPortal::appearance(e.type, e.variant);
        if (!expected.insert(id).second || GiantsPortal::appearance(e.base, 0) != e.base)
            return 1;
        GiantsPortal normal, alternate;
        auto read = [&cache](GiantsPortal& model, int key) {
            if (!model.load(key, (cache / (std::to_string(key) + ".portal")).string()))
                return false;
            model.render(float(model.spawn));
            return true;
        };
        if (!read(normal, e.base) || !read(alternate, id))
            return 1;
        size_t changed = 0;
        for (size_t i = 0; i < normal.pixels.size(); i++)
            changed += std::memcmp(&normal.pixels[i], &alternate.pixels[i], sizeof(GiantsPortal::Pixel)) != 0;
        if (changed < 1000)
        {
            std::cerr << "Duplicate appearance " << id << "\n";
            return 1;
        }
    }
    int actors = 0, frames = 0;
    for (const auto& file : std::filesystem::directory_iterator(cache))
    {
        if (file.path().extension() != ".portal")
            continue;
        // The launcher requests exact decimal IDs. Desktop sync can leave extra
        // copies such as "10 2.portal" that are not aliases for "10.portal".
        const auto stem = file.path().stem().string();
        if (stem.empty() || stem.find_first_not_of("0123456789") != std::string::npos)
        {
            std::cerr << "Ignoring non-ID file " << file.path() << "\n";
            continue;
        }
        if (stem.size() > 6 || !expected.erase(std::stoi(stem)))
            return 1;
        launcher_ui::GiantsPortal model;
        if (!model.load(actors++, file.path().string()))
        {
            std::cerr << "Cannot load " << file.path() << "\n";
            return 1;
        }
        // Compare projected distance (including depth) to the original vertices.
        // A rotating camera may change the silhouette, never the magnification.
        const float scale = model.scale;
        assert(model.views.back().scale == scale);
        for (unsigned i = 0; i < model.spawn + model.idle; i++)
        {
            model.yaw = i * .105f;
            static_assert(model.pitch == .06f);
            model.render(i + .4f);
            const auto& piece = model.parts.back();
            const auto n = piece.coords.size();
            const auto next = i + 1 < model.spawn + model.idle ? i + 1 : model.spawn;
            auto sample = [&](size_t v, int axis) {
                auto p = model.views[std::min(i, model.spawn)].scale;
                auto q = model.views[std::min(next, model.spawn)].scale;
                assert(q >= p && (i < model.spawn || (p == scale && q == scale)));
                return .6f * p * piece.poses[3 * (i * n + v) + axis] + .4f * q * piece.poses[3 * (next * n + v) + axis];
            };
            const auto a = model.points.front();
            for (size_t j = 1; j < n; j += 19)
            {
                const auto b = model.points[j];
                const float before =
                    std::hypot(sample(j, 0) - sample(0, 0), sample(j, 1) - sample(0, 1), sample(j, 2) - sample(0, 2));
                const float after = std::hypot(b.x - a.x, b.y - a.y, b.z - a.z);
                if (std::abs(before - after) > .05f)
                {
                    std::cerr << "Camera scale changed in " << file.path() << " pose " << i << "\n";
                    return 1;
                }
            }
            if (std::none_of(model.pixels.begin(), model.pixels.end(), [](auto pixel) { return pixel.a != 0; }))
            {
                std::cerr << "Empty pose in " << file.path() << " frame " << i << "\n";
                return 1;
            }
            frames++;
        }
        model.render(float(model.spawn));
        auto first = model.depth;
        model.render(float(model.spawn + model.idle));
        if (first != model.depth)
        {
            std::cerr << "Idle did not loop in " << file.path() << "\n";
            return 1;
        }
        if (model.load(-2, "") || !model.parts.empty())
            return 1;
    }
    std::cout << actors << " actors, " << frames << " animated frames\n";
    return expected.empty() && actors == 67 ? 0 : 1;
}
