#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <fstream>
#include <vector>
#include <string>

namespace launcher_ui
{
    // Read-only preview of frames sampled from the disc at 30 Hz. Never touches a portal seat.
    struct GiantsPortal
    {
        static constexpr int W = 576, H = 448;
        struct UV
        {
            float u, v;
        };
        struct Point
        {
            float x, y, z;
        };
        struct Pixel
        {
            uint8_t r, g, b, a;
        };
        struct Texture
        {
            unsigned w, h;
            std::vector<Pixel> rgba;
        };
        struct Piece
        {
            unsigned map;
            std::vector<UV> coords;
            std::vector<Pixel> colors;
            std::vector<uint16_t> faces;
            std::vector<int16_t> poses;
        };
        // The five older special figures have dedicated type IDs. Giants' own
        // alternate editions use the low 12 bits of the figure's variant ID.
        static constexpr int appearance(int type, uint16_t variant)
        {
            int deco = 0;
            switch (type)
            {
            case 0:
            case 18: deco = 0xc02; break;
            case 10:
            case 15:
            case 26: deco = 0xc03; break;
            case 100: deco = 0x403; break;
            case 102:
            case 109:
            case 112: deco = 0x602; break;
            case 103:
            case 105:
            case 108: deco = 0x402; break;
            case 106:
            case 110: deco = 0x603; break;
            default: return type;
            }
            return (variant & 0xfff) == deco ? 1000 + type : type;
        }
        int type = -1;
        unsigned spawn = 0, idle = 0;
        std::vector<Piece> parts;
        std::vector<Texture> textures;
        std::vector<float> depth;
        std::vector<Pixel> pixels, opaque;
        std::vector<Point> points;
        float yaw = -.32f;
        static constexpr float pitch = .06f;
        uint64_t start = 0;
        bool idleStart = false;
        float scale = 1, feet = 0;
        // During idle the entire loop shares one projection. Every yaw of a
        // vertex lies inside a circle of radius hypot(x,z). Account for the
        // fixed pitch when projecting that circle onto the vertical axis too.
        struct Bounds
        {
            float radius = 0, top = -1e9f, bottom = 1e9f;
            void add(float x, float y, float z)
            {
                const float r = std::sqrt(x * x + z * z);
                radius = std::max(radius, r);
                top = std::max(top, y * std::cos(pitch) + r * std::sin(pitch));
                bottom = std::min(bottom, y * std::cos(pitch) - r * std::sin(pitch));
            }
            float fit() const
            {
                return std::min((W * .5f - 9) / std::max(1.f, radius), (H - 18.f) / std::max(1.f, top - bottom));
            }
        };
        struct View
        {
            float scale, center;
        };
        std::vector<View> views;
        Bounds restingBounds;
        std::vector<Bounds> dressed;
        void measureBody()
        {
            dressed.assign(spawn + 1, {});
            auto measure = [&](const Piece& g) {
                const auto stride = 3 * g.coords.size();
                for (unsigned f = 0; f < spawn + idle; f++)
                {
                    auto& box = dressed[std::min(f, spawn)];
                    auto p = g.poses.data() + f * stride;
                    for (size_t i = 0; i < stride; i += 3)
                        box.add(p[i], p[i + 1], p[i + 2]);
                }
            };
            for (size_t i = 0; i < parts.size(); ++i)
                if (!(hidden & (uint64_t(1) << i)))
                    measure(parts[i]);
            for (const auto& group : equipment)
                for (const auto& part : group.parts)
                    measure(part);
        }
        struct Outfit
        {
            std::vector<Piece> parts;
            std::vector<Texture> textures;
            std::vector<float> pose;
            bool translucent = false;
        };
        struct Tier
        {
            unsigned group, mask, value;
            uint64_t hide;
        };
        std::vector<Tier> tiers;
        Outfit hat;
        std::vector<Outfit> equipment;
        uint64_t hidden = 0;
        static unsigned loadout(const auto& stats) { return (stats.upgrades & 0x3ffu) | ((stats.wowPow & 1u) << 10); }
        std::string wardrobe;
        unsigned worn = 0, weapon = 0;
        float outfitFit = 1;
        void fitOutfit()
        {
            if (dressed.empty())
                return;
            auto bounds = dressed;
            if (!hat.parts.empty())
                for (unsigned f = 0; f < spawn + idle; ++f)
                {
                    auto m = hat.pose.data() + 12 * f;
                    auto& box = bounds[std::min(f, spawn)];
                    for (const auto& g : hat.parts)
                        for (size_t i = 0; i < g.coords.size(); ++i)
                        {
                            auto p = g.poses.data() + 3 * i;
                            auto axis = [&](int a) {
                                auto b = m + 4 * a;
                                return std::clamp(b[0] * p[0] + b[1] * p[1] + b[2] * p[2] + b[3], -90000.f, 90000.f);
                            };
                            box.add(axis(0), axis(1), axis(2));
                        }
                }
            const auto& loop = restingBounds = bounds.back();
            const float fixed = std::min(scale, loop.fit());
            outfitFit = fixed / scale;
            // Keep the feet near the portal. A taller weapon can use the
            // space under the feet before requiring any extra distance.
            auto center = [](const Bounds& b, float size, float preferred) {
                return std::max(8.f + b.top * size, std::min(preferred, H - 8.f + b.bottom * size));
            };
            const float resting = center(loop, fixed, H * .89f - fixed * feet);
            views.assign(spawn + 1, { fixed, resting });
            // A few summons open with exaggerated reach, e.g. Fright Rider's
            // vertical spear. Allow one smooth approach during the entrance.
            // Never follow breathing or the stick, and never pull back again.
            for (unsigned i = 0; i < spawn; i++)
            {
                float allowed = std::min(fixed, bounds[i].fit());
                if (allowed == fixed)
                    continue;
                for (unsigned f = 0; f < spawn; f++)
                {
                    float t = std::clamp((float(f) - i) / std::min(14.f, float(spawn - i)), 0.f, 1.f);
                    views[f].scale = std::min(views[f].scale, allowed + (fixed - allowed) * t * t * (3 - 2 * t));
                }
            }
            for (unsigned i = 0; i < spawn; i++)
                views[i].center = center(bounds[i], views[i].scale, resting);
            // Ease the displacement of tall leaps while respecting both edges.
            for (int pass = 0; pass < 5; pass++)
                for (unsigned i = 0; i < spawn; i++)
                {
                    float y = (views[i ? i - 1 : i].center + 2 * views[i].center + views[i + 1].center) * .25f;
                    views[i].center = center(bounds[i], views[i].scale, y);
                }
        }
        // Hide duplicate path presets. Wow Pow is a separate Series 2
        // demonstration even when browsing the original figure.
        unsigned previewOptions(unsigned pathA, unsigned pathB) const
        {
            unsigned options = 0;
            bool different = false;
            for (auto& t : tiers)
            {
                if (t.mask == 1024)
                {
                    options |= 4;
                    continue;
                }
                bool a = (pathA & t.mask) == t.value, b = (pathB & t.mask) == t.value;
                if (a)
                    options |= 1;
                if (b)
                    options |= 2;
                different |= a != b;
            }
            return different ? options : options & ~2u;
        }
        bool raisedMount() const
        {
            if (equipment.empty())
                return false;
            switch (type)
            {
            case 4:
            case 404: return weapon & 512; // Bash's horned armor
            case 21: return weapon & 1024; // Futurecannon
            case 102:
            case 1102: return (weapon & 259) == 259; // Crusher
            case 112:
            case 1112: return (weapon & 257) == 257; // Tree Rex
            default: return false;
            }
        }
        bool equip(unsigned number, unsigned upgrades)
        {
            if (worn == number && weapon == upgrades)
                return false;
            const bool raised = raisedMount();
            if (weapon != upgrades)
            {
                equipment.clear();
                hidden = 0;
                weapon = upgrades;
                std::array<int, 8> active;
                active.fill(-1);
                for (int i = 0; i < int(tiers.size()); ++i)
                    if ((upgrades & tiers[i].mask) == tiers[i].value)
                        active[tiers[i].group] = i;
                for (int i : active)
                {
                    if (i < 0)
                        continue;
                    GiantsPortal gear;
                    auto path = wardrobe + std::to_string(type) + "-" + std::to_string(i) + ".gear";
                    if (gear.load(-2, path) && gear.spawn == spawn && gear.idle == idle)
                    {
                        equipment.push_back(
                            { std::move(gear.parts), std::move(gear.textures), {}, type == 21 && tiers[i].group == 1 });
                        hidden |= tiers[i].hide;
                    }
                }
                measureBody();
            }
            if (worn != number || (number && raised != raisedMount()))
                loadHat(number);
            fitOutfit();
            return true;
        }
        void loadHat(unsigned number)
        {
            hat = {};
            worn = number;
            outfitFit = 1;
            if (!number || number > 96 || parts.empty())
                return;
            auto path = wardrobe + std::to_string(type);
            std::ifstream input;
            if (raisedMount())
                input.open(path + "-armor.rig", std::ios::binary);
            if (!input.is_open())
                input.open(path + ".rig", std::ios::binary);
            uint32_t head[3]{};
            if (!input.read((char*)head, 12) || head[0] != 0x31524847 || head[1] != spawn + idle || head[2] > 100)
                return;
            std::vector<float> matrices((spawn + idle) * 12);
            for (unsigned i = 0; i < head[2]; i++)
            {
                uint32_t index;
                if (!input.read((char*)&index, 4) || !input.read((char*)matrices.data(), matrices.size() * 4))
                    return;
                if (index && index != number)
                    continue;
                if (!std::all_of(matrices.begin(), matrices.end(), [](float f) { return std::abs(f) < 100000.f; }))
                    return;
                hat.pose = matrices;
                if (index == number)
                    break;
            }
            if (hat.pose.empty())
                return;
            GiantsPortal gear;
            if (gear.load(-2, wardrobe + "hat" + std::to_string(number) + ".mesh") && gear.spawn == 1 && gear.idle == 1)
            {
                hat.parts = std::move(gear.parts);
                hat.textures = std::move(gear.textures);
            }
        }
        bool load(int id, const std::string& file)
        {
            if (id == type)
                return !parts.empty();
            hat = {};
            tiers.clear();
            equipment.clear();
            hidden = 0;
            worn = weapon = 0;
            outfitFit = 1;
            wardrobe = file.substr(0, file.find_last_of('/') + 1) + "../wardrobe/";
            type = id;
            dressed.clear();
            views.clear();
            parts.clear();
            textures.clear();
            std::ifstream f(file, std::ios::binary | std::ios::ate);
            if (!f || f.tellg() < 20 || f.tellg() > 24 * 1024 * 1024)
                return false;
            f.seekg(0);
            auto word = [&]() {
                unsigned x = 0;
                f.read((char*)&x, 4);
                return x;
            };
            const auto version = word();
            if (version != 0x31305047 && version != 0x32305047)
                return false;
            spawn = word();
            idle = word();
            unsigned maps = word(), pieces = word();
            if (!spawn || spawn > 480 || !idle || idle > 480 || !maps || maps > 16 || !pieces || pieces > 64)
                return false;
            auto read = [&](auto& dst, size_t n) {
                dst.resize(n);
                return bool(f.read((char*)dst.data(), n * sizeof(dst[0])));
            };
            std::vector<Texture> surfaces(maps);
            std::vector<Piece> group(pieces);
            for (auto& t : surfaces)
            {
                t.w = word();
                t.h = word();
                if (!t.w || !t.h || t.w > 512 || t.h > 512 || !read(t.rgba, t.w * t.h))
                    return false;
            }
            for (auto& g : group)
            {
                unsigned count = word(), indexCount = word();
                g.map = word();
                if (!count || count > 16000 || !indexCount || indexCount > 96000 || indexCount % 3 || g.map >= maps)
                    return false;
                if (!read(g.coords, count) || (version == 0x32305047 && word() && !read(g.colors, count)) ||
                    !read(g.faces, indexCount) || !read(g.poses, 3 * count * (idle + spawn)))
                    return false;
                for (auto v : g.coords)
                    if (!(std::abs(v.u) < 24 && std::abs(v.v) < 24))
                        return false;
                for (auto n : g.faces)
                    if (n >= count)
                        return false;
            }
            parts.swap(group);
            textures.swap(surfaces);
            if (id >= 0 && id < 2000)
            {
                std::ifstream kit(wardrobe + std::to_string(id) + ".kit");
                unsigned count, size;
                if (kit >> count >> size && count == parts.size() && size <= 32)
                {
                    tiers.resize(size);
                    for (auto& row : tiers)
                        if (!(kit >> row.group >> row.mask >> row.value >> row.hide) || row.group >= 8 || !row.value ||
                            (row.value & ~row.mask))
                        {
                            tiers.clear();
                            break;
                        }
                }
            }
            if (id != -2)
            {
                measureBody();
                feet = std::max(1.f, -dressed.back().bottom);
                scale = std::min(H * .60f / std::max(1.f, dressed.back().radius), H * .414f / feet);
                scale = std::min(scale, dressed.back().fit());
                fitOutfit();
            }
            return true;
        }
        void render(float frame)
        {
            depth.assign(W * H, -1e6f);
            pixels.assign(W * H, {});
            float s = std::sin(yaw), c = std::cos(yaw), ct = std::cos(pitch), st = std::sin(pitch);
            unsigned k = unsigned(frame);
            if (k >= spawn)
                k = spawn + (k - spawn) % idle;
            unsigned next = k + 1 < spawn + idle ? k + 1 : spawn;
            float blend = frame - std::floor(frame);
            // Blend projected endpoints so intermediate samples also stay inside the frame.
            const auto& from = views[std::min(k, spawn)];
            const auto& to = views[std::min(next, spawn)];
            const float centerY = from.center + (to.center - from.center) * blend;
            const float weight0 = from.scale * (1 - blend), weight1 = to.scale * blend;
            // The Arkeyan Armor crystal is a transparent material.
            bool translucent = false;
            auto draw = [&](Piece& g, const Texture& tex, const float* pose) {
                unsigned n = g.coords.size();
                points.resize(n);
                for (unsigned j = 0; j < n; ++j)
                {
                    auto sample = [&](unsigned f, unsigned axis) -> float {
                        if (!pose)
                            return g.poses[(f * n + j) * 3 + axis];
                        const float* m = pose + f * 12 + axis * 4;
                        const auto* p = g.poses.data() + 3 * j;
                        return std::clamp(m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3], -90000.f, 90000.f);
                    };
                    auto pos = [&](unsigned axis) { return weight0 * sample(k, axis) + weight1 * sample(next, axis); };
                    float x = pos(0), y = pos(1), z = pos(2), z0 = c * z - s * x;
                    points[j] = { W * .5f + c * x + s * z, centerY + st * z0 - ct * y, ct * z0 + st * y };
                }
                for (size_t i = 0; i < g.faces.size(); i += 3)
                {
                    unsigned ia = g.faces[i], ib = g.faces[i + 1], ic = g.faces[i + 2];
                    auto a = points[ia], b = points[ib], d = points[ic];
                    float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = d.x - a.x, vy = d.y - a.y,
                          vz = d.z - a.z;
                    float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
                    if (std::abs(nz) < .018f)
                        continue;
                    float light = std::clamp((-.38f * nx - .65f * ny + .64f * nz) * (nz < 0 ? -1 : 1) /
                                                 std::sqrt(nx * nx + ny * ny + nz * nz),
                        -.6f, 1.f);
                    float shade = 1.04f + .22f * light;
                    int x0 = std::max(0, int(std::min({ a.x, b.x, d.x }))),
                        x1 = std::min(W - 1, int(std::max({ a.x, b.x, d.x })));
                    int y0 = std::max(0, int(std::min({ a.y, b.y, d.y }))),
                        y1 = std::min(H - 1, int(std::max({ a.y, b.y, d.y })));
                    UV uv = g.coords[ia], q1 = g.coords[ib], q2 = g.coords[ic];
                    float det = 1.f / nz;
                    for (int y = y0; y <= y1; y++)
                        for (int x = x0; x <= x1; x++)
                        {
                            float q = ((x - a.x) * vy - (y - a.y) * vx) * det,
                                  r = ((y - a.y) * ux - (x - a.x) * uy) * det;
                            if (q < 0 || r < 0 || q + r > 1.00001f)
                                continue;
                            int j = y * W + x;
                            float z = a.z + q * uz + r * vz;
                            if (z <= depth[j])
                                continue;
                            float u = uv.u + q * (q1.u - uv.u) + r * (q2.u - uv.u);
                            float v = uv.v + q * (q1.v - uv.v) + r * (q2.v - uv.v);
                            auto wrap = [](float t, unsigned w) {
                                return std::min(w - 1, unsigned((t - std::floor(t)) * w));
                            };
                            auto color = tex.rgba[wrap(1.f - v, tex.h) * tex.w + wrap(u, tex.w)];
                            if (!g.colors.empty())
                            {
                                auto tint = [&](uint8_t x, uint8_t Pixel::* channel) {
                                    float t = g.colors[ia].*channel;
                                    t += q * (g.colors[ib].*channel - g.colors[ia].*channel) +
                                         r * (g.colors[ic].*channel - g.colors[ia].*channel);
                                    return uint8_t(std::clamp(x * t / 127.f, 0.f, 255.f));
                                };
                                color = { tint(color.r, &Pixel::r), tint(color.g, &Pixel::g), tint(color.b, &Pixel::b),
                                    255 };
                            }
                            auto lit = [&](uint8_t x) { return uint8_t(std::min(255.f, x * shade)); };
                            if (translucent && opaque[j].a)
                            {
                                auto mix = [&](uint8_t a, uint8_t b) { return uint8_t((lit(a) + 2 * b) / 3); };
                                auto under = opaque[j];
                                pixels[j] = { mix(color.r, under.r), mix(color.g, under.g), mix(color.b, under.b),
                                    255 };
                            }
                            else
                                pixels[j] = { lit(color.r), lit(color.g), lit(color.b),
                                    uint8_t(translucent ? 96 : 255) };
                            depth[j] = z;
                        }
                }
            };
            for (auto& g : parts)
            {
                if (hidden & (uint64_t(1) << (&g - parts.data())))
                    continue;
                draw(g, textures[g.map], nullptr);
            }
            for (auto& g : hat.parts)
                draw(g, hat.textures[g.map], hat.pose.data());
            for (bool pass : { false, true })
            {
                translucent = pass;
                // Composite the nearest shell once, even where its triangles
                // overlap. This prevents bright seams from changing with yaw.
                if (pass &&
                    std::any_of(equipment.begin(), equipment.end(), [](const Outfit& o) { return o.translucent; }))
                    opaque = pixels;
                for (auto& kit : equipment)
                    if (kit.translucent == pass)
                        for (auto& g : kit.parts)
                            draw(g, kit.textures[g.map], nullptr);
            }
        }
    };
}
