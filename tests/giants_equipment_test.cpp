#include "launcher/ui/giants_portal.h"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <iostream>
using launcher_ui::GiantsPortal;
int main(int argc, char** argv)
{
    std::filesystem::path root = argc > 1 ? argv[1] : "private/portal";
    int total = 0, props = 0, clips = 0, tiers = 0, poses = 0;
    struct Stats
    {
        unsigned upgrades, wowPow;
    };
    assert(GiantsPortal::loadout(Stats{ 0xfc00, 0 }) == 0);
    assert(GiantsPortal::loadout(Stats{ 0xfffc, 1 }) == 2044);
    for (auto& f : std::filesystem::directory_iterator(root))
    {
        auto key = f.path().stem().string();
        if (f.path().extension() != ".portal" || key.find_first_not_of("0123456789") != std::string::npos)
            continue;
        const int id = std::stoi(key);
        GiantsPortal model;
        assert(model.load(id, f.path().string()));
        auto options = model.previewOptions(1021, 1023);
        if (id == 16 || id == 23)
            assert(options == 4);
        if (id == 107 || id == 112)
            assert(options == 3);
        assert(options || std::filesystem::exists(root / (key + ".demo")));
        if (id == 21)
        {
            model.equip(0, 129);
            assert(model.equipment.empty());
            model.equip(0, 257);
            assert(model.equipment.size() == 1);
        }
        ++total;
        auto path = root / (key + ".demo");
        if (std::filesystem::exists(path))
        {
            GiantsPortal demo;
            assert(demo.load(id + 2000, path.string()));
            demo.equip(1, 0);
            assert(!demo.hat.parts.empty());
            demo.render(demo.spawn);
            auto a = demo.depth;
            demo.render(demo.spawn + demo.idle / 2);
            assert(a != demo.depth);
            ++clips;
        }
        else
            assert(!model.tiers.empty());
        if (!model.tiers.empty())
            ++props;
        for (auto& rule : model.tiers)
        {
            assert(rule.value && rule.group < 8);
            model.equip(0, 0);
            assert(!model.hidden && model.equipment.empty());
            model.equip(0, rule.value);
            assert(!model.equipment.empty());
            assert((model.hidden & rule.hide) == rule.hide);
            assert(!model.equip(0, rule.value));
            bool visible = false;
            for (float yaw : { -.32f, 1.57f, 3.14f, -1.57f })
            {
                model.yaw = yaw;
                model.render(model.spawn + 2);
                auto pixels = model.pixels;
                // Keep the displaced originals hidden. The new geometry itself must be visible.
                auto gear = std::move(model.equipment);
                model.equipment.clear();
                model.render(model.spawn + 2);
                model.equipment = std::move(gear);
                if (std::memcmp(pixels.data(), model.pixels.data(), pixels.size() * sizeof(GiantsPortal::Pixel)))
                {
                    visible = true;
                    break;
                }
            }
            if (!visible)
            {
                std::cerr << "Invisible " << id << " condition " << rule.value << "\n";
                return 1;
            }
            ++tiers;
        }
        for (unsigned state : { 1021u, 1023u, 2045u, 2047u })
        {
            model.equip(1, state);
            assert(!model.hat.parts.empty());
            unsigned groups = 0;
            for (auto& rule : model.tiers)
                if ((rule.mask & state) == rule.value)
                    groups |= 1u << rule.group;
            assert(model.equipment.size() == size_t(__builtin_popcount(groups)));
            for (unsigned frame : { 0u, model.spawn, model.spawn + model.idle - 1 })
            {
                model.render(frame + .25f);
                ++poses;
            }
        }
        model.equip(0, 0);
        assert(!model.hidden && model.equipment.empty());
    }
    std::cout << total << " appearances, " << props << " with gear, " << tiers << " visible tiers, " << clips
              << " animation previews, " << poses << " combined hat and gear samples\n";
    return total == 67 && props == 57 && tiers == 145 && clips == 18 ? 0 : 1;
}
