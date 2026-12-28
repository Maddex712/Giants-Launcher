// Run against the owner's prepared cache. Exercises every distinct active set
// of tiers, including intermediate purchases and the two upgrade branches.
#include "launcher/ui/giants_portal.h"
#include <atomic>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <set>
#include <thread>
using launcher_ui::GiantsPortal;
namespace fs = std::filesystem;
std::atomic<unsigned> poses{}, actors{}, clips{}, states{}, armored{};
void sweep(GiantsPortal& m)
{
    assert(m.views.size() == m.spawn + 1);
    const auto fixed = m.views.back();
    auto ct = std::cos(m.pitch), st = std::sin(m.pitch);
    for (unsigned f = 0; f < m.spawn + m.idle; ++f)
    {
        auto view = m.views[std::min(f, m.spawn)];
        assert(view.scale > 0 && view.scale <= fixed.scale);
        if (f)
            assert(view.scale >= m.views[std::min(f - 1, m.spawn)].scale);
        // Bound the continuous rotation, independent of the rasterizer. The
        // support of the XZ circle along projected Y is radius * sin(pitch).
        auto vertex = [&](float x, float y, float z) {
            float r = std::sqrt(x * x + z * z) * view.scale;
            float cy = view.center - ct * y * view.scale;
            if (!(r <= m.W * .5f - 7 && cy - st * r >= 7 && cy + st * r <= m.H - 7))
            {
                std::cerr << "Outside frame: " << m.type << " bits " << m.weapon << " pose " << f << "\n";
                std::abort();
            }
        };
        auto part = [&](auto& g) {
            auto n = g.coords.size();
            auto p = g.poses.data() + 3 * n * f;
            for (size_t i = 0; i < n; i++, p += 3)
                vertex(p[0], p[1], p[2]);
        };
        for (size_t i = 0; i < m.parts.size(); ++i)
            if (!((m.hidden >> i) & 1))
                part(m.parts[i]);
        for (auto& group : m.equipment)
            for (auto& g : group.parts)
                part(g);
        for (auto& g : m.hat.parts)
        {
            auto a = m.hat.pose.data() + 12 * f;
            auto p = g.poses.data();
            for (size_t i = 0; i < g.coords.size(); i++, p += 3)
            {
                auto v = [&](int k) {
                    auto b = a + k * 4;
                    return p[0] * b[0] + p[1] * b[1] + p[2] * b[2] + b[3];
                };
                vertex(v(0), v(1), v(2));
            }
        }
        m.yaw = .137f * f - .32f;
        m.render(f + .375f);
        assert(m.views.back().scale == fixed.scale && m.views.back().center == fixed.center);
        assert(std::any_of(m.pixels.begin(), m.pixels.end(), [](auto p) { return p.a != 0; }));
        ++poses;
    }
}
void check(const fs::path& path)
{
    const int id = std::stoi(path.stem().string());
    GiantsPortal model;
    assert(model.load(id, path.string()));
    std::set<std::array<int, 8>> seen;
    for (unsigned bits = 0; bits < 2048; ++bits)
    {
        if ((bits & 3) == 2 || (!(bits & 1) && (bits & 448)))
            continue;
        std::array<int, 8> active{};
        for (size_t i = 0; i < model.tiers.size(); ++i)
        {
            auto t = model.tiers[i];
            if ((bits & t.mask) == t.value)
                active[t.group] = int(i + 1);
        }
        if (!seen.insert(active).second)
            continue;
        model.equip(0, bits);
        assert(
            std::count_if(active.begin(), active.end(), [](auto v) { return v != 0; }) == int(model.equipment.size()));
        sweep(model);
        ++states;
    }
    // Change the upgrades without changing the equipped hat, in both directions.
    model.equip(1, 0);
    auto original = model.hat.pose;
    unsigned full = id == 102 || id == 1102 ? 2047 : 2045;
    model.equip(1, full);
    if (model.raisedMount())
    {
        assert(model.hat.pose != original);
        for (unsigned h = 1; h <= 96; h++)
        {
            model.equip(h, full);
            assert(!model.hat.parts.empty());
            model.render(model.spawn + .5f * model.idle);
            ++armored;
        }
    }
    model.equip(1, full);
    sweep(model);
    model.equip(1, 0);
    assert(model.hat.pose == original);
    auto demo = fs::path(path).replace_extension(".demo");
    if (fs::exists(demo))
    {
        assert(model.load(id + 2000, demo.string()));
        model.equip(1, 0);
        sweep(model);
        ++clips;
    }
    ++actors;
}
int main(int argc, char** argv)
{
    std::vector<fs::path> paths;
    for (const auto& f : fs::directory_iterator(argc > 1 ? argv[1] : "private/portal"))
        if (f.path().extension() == ".portal" &&
            f.path().stem().string().find_first_not_of("0123456789") == std::string::npos)
            paths.push_back(f.path());
    std::atomic<unsigned> cursor{};
    std::thread pool[3];
    for (auto& thread : pool)
        thread = std::thread([&] {
            for (;;)
            {
                unsigned i = cursor++;
                if (i >= paths.size())
                    return;
                check(paths[i]);
                if (i % 10 == 0)
                    std::cout << paths[i].stem().string() << " checked, " << poses << " poses so far" << std::endl;
            }
        });
    for (auto& thread : pool)
        thread.join();
    std::cout << actors << " appearances, " << states << " distinct loadouts, " << clips << " extra clips, " << armored
              << " raised hats, " << poses << " interpolated renders, all angles inside margins\n";
    return actors == 67 && clips == 18 && armored == 7 * 96 ? 0 : 1;
}
