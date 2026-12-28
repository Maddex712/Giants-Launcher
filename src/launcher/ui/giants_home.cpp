// Giants handheld home. This is a view of the existing session, not a separate collection or settings store.
#include "launcher/ui/launcher_app.h"
#include "launcher/online/session_launch.h"
#include "shared/embedded_fonts.h"
#include "shared/collection/save_backup.h"
#include "shared/collection/datadir.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include "launcher/android_app.h"
#include <fstream>
#include "shared/collection/progress.h"
#include <cstdlib>
#include <bit>
#ifdef __ANDROID__
#include <jni.h>
#endif
#include <fmt/format.h>

namespace ui
{
    void GiantsArt(ImTextureRef, ImTextureRef);
}
namespace launcher_ui
{
    namespace
    {
        using Color = ImU32;
        constexpr auto ink = IM_COL32(250, 252, 255, 255), ice = IM_COL32(110, 241, 255, 255),
                       gold = IM_COL32(255, 208, 75, 255), soft = IM_COL32(186, 208, 239, 255),
                       navy = IM_COL32(6, 22, 46, 248), edge = IM_COL32(120, 158, 205, 115);
        struct Canvas
        {
            ImDrawList* d = ImGui::GetWindowDrawList();
            ImVec2 screen = ImGui::GetIO().DisplaySize;
            float s = std::min(screen.x / 960.f, screen.y / 540.f);
            ImFont* font;
            int id = 0;
            bool large = false, contrast = false;
            explicit Canvas(ImFont* f, bool big = false, bool dark = false) : font(f), large(big), contrast(dark) {}
            ImVec2 pt(float x, float y) const
            {
                return { (screen.x - 960 * s) / 2 + x * s, (screen.y - 540 * s) / 2 + y * s };
            }
            void box(
                float x, float y, float w, float h, Color color, float radius = 0, Color border = 0, float width = 1)
            {
                if (contrast)
                {
                    if (color == navy)
                        color = IM_COL32(1, 9, 20, 255);
                    if (border == edge)
                        border = IM_COL32(132, 198, 245, 205);
                    if (border == gold)
                        width += 1;
                }
                d->AddRectFilled(pt(x, y), pt(x + w, y + h), color, radius * s);
                if (border)
                    d->AddRect(pt(x, y), pt(x + w, y + h), border, radius * s, 0, width * s);
            }
            void txt(float x, float y, float h, const std::string& text, Color color = ink, float align = 0,
                float limit = 900)
            {
                if (contrast && color == soft)
                    color = ink;
                h *= large && h <= 19 ? 1.44f : 1.28f;
                auto size = font->CalcTextSizeA(h * s, FLT_MAX, 0, text.c_str());
                if (size.x > limit * s)
                {
                    h *= limit * s / size.x;
                    size = font->CalcTextSizeA(h * s, FLT_MAX, 0, text.c_str());
                }
                auto p = pt(x, y);
                p.x = std::round(p.x - size.x * align);
                p.y = std::round(p.y - size.y * .5f);
                d->AddText(font, h * s, p, color, text.c_str());
            }
            bool hit(float x, float y, float w, float h)
            {
                ImGui::SetCursorScreenPos(pt(x, y));
                ImGui::PushID(++id);
                // D-pad and face buttons already have explicit handlers. A stale touch
                // focus must never let A activate an unrelated control on the next sheet.
                bool pressed = ImGui::InvisibleButton("##tap", { w * s, h * s }, ImGuiButtonFlags_NoNavFocus)
                    && ImGui::IsMouseReleased(ImGuiMouseButton_Left);
                ImGui::PopID();
                return pressed;
            }
            bool action(float x, float y, float w, const char* key, const std::string& label, bool primary = false)
            {
                const Color fg = primary ? navy : ink;
                box(x, y, w, 42, primary ? gold : navy, 9, primary ? IM_COL32(255, 234, 166, 255) : edge, 1.3f);
                const bool wide = std::string_view(key) == "Start" || std::string_view(key) == "View";
                if (wide)
                    box(x + 9, y + 10, 46, 22, fg, 6);
                else
                    d->AddCircleFilled(pt(x + 22, y + 21), 11 * s, fg);
                txt(x + (wide ? 32 : 22), y + 21, key[1] ? 13 : 16, key, primary ? gold : navy, .5f);
                txt(x + w * .5f + (wide ? 24 : 12), y + 21, 18, label, fg, .5f, w - (wide ? 65 : 47));
                return hit(x, y, w, 42);
            }
            void art(const ArtTexture* a, float x, float y, float w, float h, Color tint = IM_COL32_WHITE)
            {
                if (!a || !a->texture || a->aspect <= 0)
                    return;
                float width = std::min(w, h * a->aspect), height = width / a->aspect;
                x += (w - width) / 2;
                y += (h - height) / 2;
                d->AddImage(Ref(a->texture), pt(x, y), pt(x + width, y + height), a->uv0, a->uv1, tint);
            }
            void portal(float x, float y, float w, Color tint)
            {
                auto col = [tint](int a) { return (tint & 0xffffffu) | (Color(a) << 24); };
                for (int i = 30; i > 0; i--)
                    d->AddEllipseFilled(pt(x, y), { w * i * s / 30, w * i * s / 180 }, col(10), 0, 90);
                for (float r : { .76f, .85f, 1.f })
                {
                    for (int i = 8; i > 0; i--)
                        d->AddEllipse(pt(x, y), { w * r * s, w * r * s * .165f }, col(12), 0, 96, i * s);
                    d->AddEllipse(
                        pt(x, y), { w * r * s, w * r * s * .165f }, r == .85f ? ink : col(200), 0, 96, 1.1f * s);
                }
            }
        };
    }
    const ArtTexture* App::HandheldArt(const std::string& path, int pixels)
    {
        if (path.empty())
            return nullptr;
        auto k = fmt::format("giants odin {} {}", pixels, path);
        auto [it, fresh] = m_cachedArt.try_emplace(k);
        if (fresh)
        {
            it->second.pending = true;
            m_pictures.Request(ArtPictureKey + k, [path, pixels] { return DecodeArt(path, false, pixels); });
        }
        return it->second ? &it->second : nullptr;
    }
    // Render one focused figure per sheet. A pending load never blocks the event loop.
    bool App::LoadPreview(GiantsPortal& actor, int id)
    {
        auto& v = m_giants;
        if (v.safeMode || id < 0)
            return false;
        if (actor.type == id)
            return !actor.parts.empty();
        if (v.spare.type == id)
        {
            std::swap(actor, v.spare);
            actor.start = 0;
            return !actor.parts.empty();
        }
        if (v.loading.valid())
        {
            if (v.loading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                v.wake = SDL_GetTicks() + 16;
                return false;
            }
            auto loaded = v.loading.get();
            if (loaded.type == id)
            {
                v.spare = std::move(actor);
                actor = std::move(loaded);
                return !actor.parts.empty();
            }
            v.spare = std::move(loaded);
        }
        const auto root = GameDataFolder("giants") / "launcher-cache";
        auto path = datadir::Text(
            id >= 4000 ? root / "motions" / (std::to_string(id) + ".motion")
                       : root / "portal" /
                             (id >= 2000 ? std::to_string(id - 2000) + ".demo" : std::to_string(id) + ".portal"));
        v.loading = std::async(std::launch::async, [id, path] {
            GiantsPortal actor;
            actor.load(id, path);
            return actor;
        });
        v.wake = SDL_GetTicks() + 16;
        return false;
    }

    bool App::IdlePreview(
        const collection::Toy* toy, uint16_t variant, ImVec2 at, float side, unsigned hat, unsigned upgrades)
    {
        if (!toy || !ImGui::IsRectVisible(at, { at.x + side, at.y + side }))
            return false;
        auto& v = m_giants;
        auto& actor = v.sheet;
        int key = GiantsPortal::appearance(toy->type, variant);
        if (!LoadPreview(actor, key))
            return false;
        if (!v.sheetTexture)
        {
            v.sheetTexture = SDL_CreateTexture(
                m_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, GiantsPortal::W, GiantsPortal::H);
            if (!v.sheetTexture)
                return false;
            SDL_SetTextureBlendMode(v.sheetTexture, SDL_BLENDMODE_BLEND);
        }
        auto now = SDL_GetTicks();
        if (actor.equip(hat, upgrades) || v.sheetKey != key || (!ui::Ctx().reduceMotion && now >= v.sheetTick + 50))
        {
            actor.yaw = -.32f;
            actor.render(actor.spawn + float((now % 1000000) * .03));
            SDL_UpdateTexture(v.sheetTexture, nullptr, actor.pixels.data(), GiantsPortal::W * 4);
            v.sheetTick = now;
            v.sheetKey = key;
        }
        if (!ui::Ctx().reduceMotion)
            v.wake = v.sheetTick + 50;
        float h = side * GiantsPortal::H / GiantsPortal::W;
        ImGui::GetWindowDrawList()->AddImage(
            Ref(v.sheetTexture), { at.x, at.y + (side - h) / 2 }, { at.x + side, at.y + (side + h) / 2 });
        return true;
    }

    void App::StepSetting(int step)
    {
        if (m_un.stage != UninstallStage::Closed || m_uninstalled)
            return;
        CancelCaptures();
        if (m_page == Page::GameSettings)
            ShowGameTab(GameTab((int(m_gameTab) + step + 5) % 5));
        else
            m_tab = SettingsTab((int(m_tab) + step + 4) % 4);
        m_s->saveBackupsLoaded = m_s->dataSizesLoaded = false;
        RequestFocus(FocusTo::Page);
    }

    void App::DrawHandheldHeader(Page page)
    {
        const auto artRoot = GameDataFolder("giants") / "launcher-cache";
        auto scene = HandheldArt(datadir::Text(artRoot / "scenes/fullscreen_205.png"));
        auto logo = HandheldArt(datadir::Text(artRoot / "logo.png"));
        ui::GiantsArt(scene ? Ref(scene->texture) : ImTextureRef(), logo ? Ref(logo->texture) : ImTextureRef());
        const bool game = page == Page::GameSettings, settings = game || page == Page::Settings;
        const auto size = ImGui::GetIO().DisplaySize;
        auto* bg = ImGui::GetBackgroundDrawList();
        bg->AddRectFilled({ 0, 0 }, size, navy);
        if (auto* a = HandheldArt(datadir::Text(GameDataFolder("giants") / "launcher-cache/scenes/fullscreen_203.png")))
            bg->AddImage(Ref(a->texture), { 0, 0 }, size);
        bg->AddRectFilled({ 0, 0 }, size, IM_COL32(4, 18, 39, 142));
        ImGui::SetNextWindowPos({ 0, 0 });
        ImGui::SetNextWindowSize({ size.x, settings ? 151.f : 86.f });
        ImGui::Begin("##giants-top", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
        Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
        c.box(0, 0, 960, settings ? 116 : 66, navy);
        c.box(0, settings ? 115 : 65, 960, 1, edge);
        const bool locked = page == Page::Collection && m_s->collection->TakesBack();
        if (c.action(231, 12, 114, "B", "Back"))
        {
            if (locked)
            {
                ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, true);
                ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, false);
            }
            else
                Back();
        }
        const char* title = page == Page::Settings && m_un.stage != UninstallStage::Closed ? "Shared data"
                            : game                                                         ? "Giants settings"
                            : page == Page::Settings                                       ? "Launcher options"
                            : page == Page::Collection                                     ? "Toy Box"
                            : page == Page::Achievements                                   ? "Achievements"
                            : page == Page::Online                                         ? "Online"
                                                                                           : "Game hub";
        if (logo)
            c.d->AddImage(Ref(logo->texture), c.pt(362, 6), c.pt(461, 58));
        c.txt(472, 32, 26, title, gold, 0, 270);
        if (settings && m_un.stage == UninstallStage::Closed)
        {
            c.box(768, 12, 166, 42, IM_COL32(20, 52, 84, 255), 10, edge);
            c.txt(851, 33, 18, game ? "Launcher options" : "Giants settings", ice, .5f, 152);
            if (c.hit(768, 12, 166, 42))
                GoTo(game ? Page::Settings : Page::GameSettings);
        }
        else
            c.txt(925, 32, 18, ProfileName(m_profiles.Active()), soft, 1, 200);
        if (settings && m_un.stage == UninstallStage::Closed)
        {
            const char* gameTabs[] = { "Picture", "Controls", "Sound", "Manage", "Extras" };
            const char* optionTabs[] = { "General", "Controls", "Portal", "Help" };
            int n = game ? 5 : 4, active = game ? int(m_gameTab) : int(m_tab);
            float w = 844.f / n;
            for (int i = 0; i < n; i++)
            {
                float x = 58 + i * w;
                c.box(x + 3, 66, w - 6, 42, i == active ? gold : IM_COL32(20, 48, 79, 240), 8);
                c.txt(x + w / 2, 87, 19, game ? gameTabs[i] : optionTabs[i], i == active ? navy : soft, .5f, w - 14);
                if (c.hit(x, 63, w, 49) && active != i)
                    StepSetting(i - active);
            }
            constexpr auto left = "L1", right = "R1";
            c.txt(32, 87, 16, left, ice, .5f);
            c.txt(928, 87, 16, right, ice, .5f);
#if !defined(__ANDROID__)
            if (m_testPadWalk)
                m_drawn["giants-tabs"] = std::string(left) + " " + right;
#endif
        }
        ImGui::End();
    }

    void App::DrawGiantsHub()
    {
        if (m_s->disc == DiscState::Verifying && m_autoInstall.contains(m_s->discPath) && !m_s->installView)
        {
            Canvas intro(m_boldFont);
            intro.box(90, 143, 780, 254, navy, 18, edge);
            intro.txt(480, 186, 26, "Preparing Skylanders Giants", gold, .5f);
            intro.txt(480, 238, 21, m_s->verify.Stage() + "…", ink, .5f, 684);
            intro.txt(480, 300, 18, "Keep the launcher open. Your ISO stays on this device.", ice, .5f);
            intro.txt(480, 342, 17, "Disc check     /     Gallery & game     /     Ready to play", soft, .5f);
            return;
        }
        if (m_s->installer.Running() || m_s->installView)
        {
            DrawInstall(ImGui::GetCursorScreenPos(), ImGui::GetContentRegionAvail());
            return;
        }
        Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
        auto& sel = m_giants.hub;
        auto press = [&](ImGuiKey k) { return !m_pagesTaken && !m_backTaken && ImGui::IsKeyPressed(k, false); };
        if (press(ImGuiKey_GamepadDpadLeft) || press(ImGuiKey_LeftArrow))
            sel = (sel + 7) % 8;
        if (press(ImGuiKey_GamepadDpadRight) || press(ImGuiKey_RightArrow))
            sel = (sel + 1) % 8;
        if (press(ImGuiKey_GamepadDpadUp) || press(ImGuiKey_UpArrow))
            sel = (sel + 6) % 8;
        if (press(ImGuiKey_GamepadDpadDown) || press(ImGuiKey_DownArrow))
            sel = (sel + 2) % 8;
        auto slot = SlotStatus(m_s);
        if (m_s->disc == DiscState::Verifying)
            slot.text = m_s->verify.Stage() + "…";
        bool running = !m_session.Running().empty();
        const char* titles[] = { "Giants settings", "Launcher options", "Toy Box", "Profiles", "Achievements",
            "Saves & backups", "Portal settings",
            running                                    ? "Stop game"
            : slot.state == SlotState::UpdateAvailable ? "Update Giants"
            : slot.state == SlotState::ReadyToInstall  ? "Install Giants"
            : slot.state == SlotState::NoDisc          ? "Choose disc"
                                                       : "Disc & repair" };
        const char* subtitles[] = { "Picture, controls, audio & extras", "Portal, updates & help",
            "Figures, versions & portal slots", "Switch or manage profiles", "Progress and play time",
            "Back up, import or restore", "Portal mode & Toy Box options", "Manage your installation" };
        for (int i = 0; i < 8; i++)
        {
            float x = 32 + 454 * (i % 2), y = 84 + 102 * (i / 2);
            c.box(x, y, 442, 91, sel == i ? IM_COL32(47, 44, 40, 246) : navy, 12, sel == i ? gold : edge,
                sel == i ? 2 : 1);
            c.txt(x + 22, y + 30, 24, titles[i], sel == i ? gold : ink, 0, 368);
            c.txt(x + 22, y + 62, 18,
                i == 7 ? (running ? std::string("Confirm before quitting") : slot.text) : subtitles[i], soft, 0, 395);
            if (i == sel)
                c.txt(x + 411, y + 30, 20, "A", gold, .5f);
            if (c.hit(x, y, 442, 91) || (i == sel && (press(ImGuiKey_GamepadFaceDown) || press(ImGuiKey_Enter))))
            {
                sel = i;
                switch (i)
                {
                case 0: GoTo(Page::GameSettings); break;
                case 1: GoTo(Page::Settings); break;
                case 2: GoTo(Page::Collection); break;
                case 3: m_profilesOpen = true; break;
                case 4: GoTo(Page::Achievements); break;
                case 5:
                    ShowGameTab(GameTab::Manage, GameSection::Saves);
                    GoTo(Page::GameSettings);
                    break;
                case 6:
                    GoTo(Page::Settings);
                    m_tab = SettingsTab::Portal;
                    break;
                case 7:
                    if (running)
                        m_giants.confirmStop = true;
                    else if (slot.state == SlotState::ReadyToInstall)
                        StartInstall();
                    else if (slot.state == SlotState::UpdateAvailable)
                        StartInstall();
                    else if (slot.state == SlotState::NoDisc || slot.state == SlotState::DiscGone)
                        Browse();
                    else
                    {
                        ShowGameTab(GameTab::Manage, GameSection::Disc);
                        GoTo(Page::GameSettings);
                    }
                    break;
                }
            }
        }
        c.txt(480, 511, 17, m_giants.galleryWork.empty() ? "D-pad to move     ·     A to open     ·     B to return"
            : "Gallery   ·   " + m_giants.galleryWork, soft, .5f);
    }

    void App::DrawPresets()
    {
        const auto video = GameVideoSection("giants");
        const auto saved = "odin.picture." + m_profiles.active;
        const char* labels[] = { "Custom", "Battery", "Balanced", "Max quality" };
        const char* keys[] = { "fps_limit", "resolution_scale", "upscaler", "fsr_quality" };
        const char* values[][4] = { {}, { "30", "1", "off", "quality" }, { "60", "auto", "fsr3", "quality" },
            { "60", "2", "off", "quality" } };
        int selected = 0;
        for (int i = 1; i <= 3; i++)
        {
            bool match = true;
            for (int k = 0; k < 4; k++)
                if ((k != 3 || i == 2) && SettingGet(m_config, video, keys[k],
                                              k == 0   ? DefaultFrameRate("giants")
                                              : k == 1 ? "auto"
                                              : k == 2 ? "off"
                                                       : "quality") != values[i][k])
                    match = false;
            if (match)
                selected = i;
        }
        int before = selected;
        if (ui::Segmented("##picturePreset", labels, &selected) && selected != before)
        {
            auto& v = m_giants;
            if (selected == 0 && !m_config.count(saved))
            {
                Toast("Adjust any setting below to make a custom preset.");
            }
            else if (v.preset != selected || SDL_GetTicks() >= v.presetUntil)
            {
                v.preset = selected;
                v.presetUntil = SDL_GetTicks() + 6000;
                std::string changes = std::string(labels[selected]) + "   ·   ";
                for (int k = 0; k < 4; k++)
                {
                    std::string value = selected ? values[selected][k] : SettingGet(m_config, saved, keys[k]);
                    changes += (value.empty() ? "default" : value) + (k == 0      ? " FPS   "
                                                                         : k == 1 ? " scale   "
                                                                                  : "   ");
                }
                Toast(changes + "   Select again to apply");
            }
            else
            {
                v.preset = -1;
                if (before == 0 || !m_config.count(saved))
                    for (auto key : keys)
                        m_config[saved][key] = SettingGet(m_config, video, key);
                for (int k = 0; k < 4; k++)
                {
                    std::string value = selected == 0 ? SettingGet(m_config, saved, keys[k]) : values[selected][k];
                    if (value.empty())
                        m_config[video].erase(keys[k]);
                    else
                        m_config[video][keys[k]] = value;
                }
                if (!SaveConfig())
                    Toast("Could not save preset", ui::ToastKind::Error);
                else
                    Toast(std::string(labels[selected]) + " selected for the next launch.");
            }
        }
        if (m_giants.preset >= 0 && SDL_GetTicks() < m_giants.presetUntil)
        {
            auto message = std::string("Preview only    ·    Choose ") + labels[m_giants.preset] +
                           " again to apply for next launch";
            ui::Text(ui::TextStyle::Caption, message.c_str(), ui::color::InkSoft, -1);
        }
        else
            ui::Text(ui::TextStyle::Caption,
                "Battery   30 fps / 1x     •     Balanced   60 fps / FSR 3     •     Max   60 fps / 2x     •     HD "
                "set "
                "separately",
                ui::color::InkSoft, -1);
    }

    void App::HomeSound(int scene)
    {
        auto& v = m_giants;
        int volume = std::clamp(SettingInt(m_config, "odin", "volume", 45), 0, 100);
        int index = scene < 0 || volume == 0       ? -1
                    : scene == 208                 ? 2
                    : scene == 209 || scene == 203 ? 3
                    : scene == 215 || scene == 211 ? 4
                    : scene == 202 || scene == 212 ? 5
                    : scene == 0 || scene == 205   ? 1
                                                   : 0;
        if (index != v.loop)
        {
            v.loop = index;
            if (v.ambience)
                SDL_DestroyAudioStream(v.ambience);
            v.ambience = nullptr;
            SDL_free(v.loopData);
            v.loopData = nullptr;
            v.loopSize = 0;
            if (index < 0)
                return;
            const char* files[] = { "exterior_day_birds", "hub_ship_windy", "windy_ice_external", "titan_cave",
                "night_exterior", "air_docks_wind_birds" };
            auto path =
                GameDataFolder("giants") / "launcher-cache" / "ambient" / ("am_" + std::string(files[index]) + ".wav");
            SDL_AudioSpec spec{};
            if (!SDL_LoadWAV(datadir::Text(path).c_str(), &spec, &v.loopData, &v.loopSize))
                return;
            if (!SDL_WasInit(SDL_INIT_AUDIO))
                SDL_InitSubSystem(SDL_INIT_AUDIO);
            v.ambience = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            if (v.ambience)
            {
                SDL_SetAudioStreamGain(v.ambience, volume * .0025f);
                SDL_ResumeAudioStreamDevice(v.ambience);
            }
        }
        if (v.ambience && SDL_GetAudioStreamQueued(v.ambience) < 65536)
            SDL_PutAudioStreamData(v.ambience, v.loopData, v.loopSize);
    }
    void App::StopCue()
    {
        if (m_giants.sound)
            SDL_DestroyAudioStream(m_giants.sound);
        m_giants.sound = nullptr;
    }
    void App::NavigationFeedback()
    {
        auto& v = m_giants;
        const auto now = SDL_GetTicks();
        if (now - v.lastMove < 85 || !m_session.Running().empty() || m_launchPending)
            return;
        v.lastMove = now;
        if (SettingInt(m_config, "odin", "vibration", 0) && !m_openPads.empty())
            SDL_RumbleGamepad(m_openPads.front(), 9000, 15000, 32);
        if (SettingInt(m_config, "odin", "navigation", 1) && (!v.sound || SDL_GetAudioStreamQueued(v.sound) == 0))
            PlayCue(nullptr, true);
    }

    static std::string journalKey(const collection::Figure& f)
    {
        // File names distinguish two copies that share a serial. Encode
        // separators as hex before using the key in a settings section.
        std::string id = fmt::format("{}-{}-{}-", f.serial, f.type, f.variant);
        for (unsigned char c : f.file)
            id += fmt::format("{:02x}", c);
        return id;
    }
    journal::Snapshot App::ReadJournal(bool cleanExit)
    {
        journal::Snapshot snapshot;
        if (m_giants.profile.empty())
            return snapshot;
        snapshot.profile = m_giants.profile;
        snapshot.story = giants_saves::scan(savebackup::Root("giants"));
        std::error_code ec;
        m_beforeLog = std::filesystem::last_write_time(GameDataFolder("giants") / "Arkeyan.log", ec);
        for (auto& f : collection::List())
        {
            // This snapshot is read-only. A clean shutdown can leave the game's
            // own lock in place until Android reaps it. Never clear a live lock.
            if (!f.toy || f.serial.empty() || (f.lock.Busy() && (!cleanExit||f.lock.game!="giants")) ||
                f.state == figures::AreaState::Damaged)
                continue;
            auto backups = collection::Backups(f.path);
            snapshot.figures[journalKey(f)] = { f.DisplayName(), f.LastUsedIn("giants"),
                backups.empty() ? "" : backups.front(), unsigned(std::clamp(f.level, 1, 15)),
                GiantsPortal::loadout(f.stats), unsigned(f.stats.playSeconds) };
        }
        return snapshot;
    }
    void App::CloseJournal()
    {
        auto& v = m_giants;
        auto log = GameDataFolder("giants") / "Arkeyan.log";
        std::error_code ec;
        if (m_beforeGame.profile != v.profile || std::filesystem::last_write_time(log, ec) == m_beforeLog || ec)
            return;
        std::ifstream stream(log, std::ios::binary | std::ios::ate);
        if (!stream)
            return;
        stream.seekg(std::max<std::streamoff>(0, std::streamoff(stream.tellg()) - 8192));
        std::string tail((std::istreambuf_iterator<char>(stream)), {});
        if (tail.find("[texpack] at exit:") == std::string::npos)
            return;
        auto after = ReadJournal(true);
        const auto diff = journal::compare(m_beforeGame, after);
        SDL_Log("Giants journal before %zu after %zu played %zu gained %u",m_beforeGame.figures.size(),
            after.figures.size(),diff.players.size(),diff.gained);
        std::string note;
        if (diff.gained)
            note =
                fmt::format("Slot {}   ·   {} new {}", diff.slot + 1, diff.gained, diff.gained == 1 ? "star" : "stars");
        auto& prefs = v.prefs[v.profile];
        bool celebrate = diff.firstTriple && prefs["first_three"] != "1";
        if (celebrate)
        {
            prefs["first_three"] = "1";
            note += "   ·   First three-star chapter recorded";
        }
        for (auto& key : diff.players)
        {
            const auto& f = after.figures.at(key);
            auto& record = v.prefs[v.profile + ".history." + key];
            if (record["first"].empty())
                record["first"] = f.lastUse.substr(0, 10);
            auto it = diff.earned.find(key);
            if (it != diff.earned.end())
            {
                record["latest"] = it->second;
                if (!note.empty())
                    note += "   /   ";
                note += f.name + "   ·   " + it->second;
            }
        }
        if (!note.empty())
        {
            if(!diff.players.empty() && diff.earned.empty()){
                note+="   ·   "+after.figures.at(diff.players.front()).name;
                if(diff.players.size()>1)note+=fmt::format(" +{}",diff.players.size()-1);
            }
            prefs["last_session"] = note;
            v.recap = note;
            v.recapUntil = SDL_GetTicks() + 11000;
            if (celebrate)
                PlayCue(nullptr);
        }
        if ((!note.empty() || !diff.players.empty()) && !SaveHandheld())
            Toast("Could not save journal history");
    }
    bool App::SaveHandheld()
    {
        auto& v = m_giants;
        if (v.prefPath.empty() || !SaveLauncherConfig(v.prefPath, v.prefs))
            return false;
        // This copy lives with the collection. Android removes app storage
        // during an uninstall, including named teams and local checklists.
        const auto mirror = GameDataFolder("giants") / "giants-handheld-backup.ini";
        return savebackup::CopyFileAtomic(datadir::FromText(v.prefPath), mirror);
    }
    void App::PlayCue(const collection::Toy* toy, bool navigation, bool elementCue)
    {
        if ((!navigation && !SettingInt(m_config, "odin", toy && !elementCue ? "voices" : "effects", 1)) ||
            !m_session.Running().empty())
            return;
        const int volume = std::clamp(SettingInt(m_config, "odin", "volume", 45), 0, 100);
        if (!volume)
            return;
        const char* elements[] = { "water", "water", "fire", "life", "magic", "tech", "air", "undead", "earth" };
        auto path = GameDataFolder("giants") / "launcher-cache" / "cues";
        int type = toy ? toy->type : 0;
        // The four Legendary tags and Dark Spyro share their base character's voice bank.
        if (type == 28)
            type = 16;
        if (type == 404 || type == 416 || type == 419 || type == 430)
            type -= 400;
        std::string key = navigation          ? "move"
                          : elementCue && toy ? collection::ElementId(toy->element)
                          : toy               ? std::to_string(type)
                                              : elements[m_giants.element];
        SDL_AudioSpec spec{};
        Uint8* bytes = nullptr;
        Uint32 size = 0;
        auto load = [&](const std::string& name) {
            return SDL_LoadWAV(datadir::Text(path / (name + ".wav")).c_str(), &spec, &bytes, &size);
        };
        if (!load(key) &&
            (!toy || !SettingInt(m_config, "odin", "effects", 1) || !load(collection::ElementId(toy->element))))
            return;
        StopCue();
        if (!SDL_WasInit(SDL_INIT_AUDIO))
            SDL_InitSubSystem(SDL_INIT_AUDIO);
        if ((m_giants.sound = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr)))
        {
            SDL_SetAudioStreamGain(m_giants.sound, volume / 100.f);
            SDL_PutAudioStreamData(m_giants.sound, bytes, size);
            SDL_FlushAudioStream(m_giants.sound);
            SDL_ResumeAudioStreamDevice(m_giants.sound);
        }
        SDL_free(bytes);
    }

    void App::DrawGiants()
    {
        const auto artRoot = GameDataFolder("giants") / "launcher-cache";
        auto dialogSky = HandheldArt(datadir::Text(artRoot / "scenes/fullscreen_205.png"));
        auto dialogLogo = HandheldArt(datadir::Text(artRoot / "logo.png"));
        ui::GiantsArt(dialogSky ? Ref(dialogSky->texture) : ImTextureRef(),
            dialogLogo ? Ref(dialogLogo->texture) : ImTextureRef());
        auto& v = m_giants;
        auto& cp = *m_s->collection;
        if (!cp.m_opened)
            cp.Open();
        if (cp.m_model.gameId != "giants")
            cp.SelectPortalGame("giants");
        auto& model = cp.m_model;
        model.PollInBackground(SDL_GetTicks());
        if (model.Reads() != cp.m_modelReads)
        {
            cp.m_modelReads = model.Reads();
            ++cp.m_generation;
        }
        cp.SyncPortalToys();
        using namespace collection;
        const auto& cat = Catalogue::Get();
        const auto* game = model.Game();
        if (!game || game->seats.empty())
        {
            GoTo(Page::Play);
            return;
        }
        auto seat = [&](size_t n) -> const Figure* {
            return n < model.seats.size() ? model.Find(model.seats[n]) : nullptr;
        };
        const auto now = SDL_GetTicks();
        if (v.prefPath.empty())
        {
#if defined(__ANDROID__)
            if (const char* data = SDL_GetAndroidInternalStoragePath())
                v.prefPath = std::string(data) + "/giants-handheld.ini";
#endif
            if (v.prefPath.empty())
                v.prefPath = datadir::Text(GameDataFolder("giants") / "launcher-cache/giants-ui.ini");
            std::error_code missing;
            if (!std::filesystem::exists(datadir::FromText(v.prefPath), missing) && !missing)
                savebackup::CopyFileAtomic(
                    GameDataFolder("giants") / "giants-handheld-backup.ini", datadir::FromText(v.prefPath));
            v.prefs = LoadLauncherConfig(v.prefPath);
            v.safeMode = std::getenv("GIANTS_RECOVERY") != nullptr;
            if (v.safeMode)
            {
                v.staticArt = true;
                Toast("Recovered after a crash. Artwork mode until restart.");
            }
        }
        if (v.profile.empty() || v.profile != "player." + m_profiles.active)
        {
            if (m_session.Running().empty() && model.CanEditSeats() &&
                !PrepareSoloPortal(*game, SessionFile(*game)))
                Toast("Could not update the portal. Check available storage.");
            v.profile = "player." + m_profiles.active;
            v.wheelOwner.clear();
            v.priorWheel.clear();
            v.appliedWheel.clear();
            v.comparedWheel.clear();
            v.undoWheel = false;
            v.storySlot = -1;
            v.recapUntil = 0;
            v.recap.clear();
            v.room = v.motion = v.copy = 0;
            v.wheelConfirm = false;
            v.picking = false;
            v.copyType = -1;
            v.museumHats = v.requestHats = v.fromMuseum = false;
            v.shelfOpen = v.portrait = v.chapterOpen = v.crewFromGuide = v.recapOpen = false;
            v.inspect = v.details = false;
            v.panel = 0;
            v.shelf = std::clamp(SettingInt(v.prefs, v.profile, "shelf", 0), 0, 7);
            RefreshProgress(true);
            v.checklist = false;
            auto get = [&](const char* key, int max) {
                return std::clamp(SettingInt(v.prefs, v.profile, key, 0), 0, max);
            };
            v.element = get("element", 8);
            v.card = get("card", 1000);
            v.order = get("order", 4);
            v.squad = get("team", 2);
            v.seat = get("seat", 2) == 2 ? 1 : 0; // Older profiles saved the accessory as 2.
            v.row = get("row", 1000);
            v.selectedFile = SettingGet(v.prefs, v.profile, "figure");
            v.stamp.clear();
        }
        auto award = [&](const char* key, std::string note) {
            if (v.prefs[v.profile][key] == "1")
                return;
            v.prefs[v.profile][key] = "1";
            v.recap = std::move(note);
            v.recapUntil = now + 6500;
            v.saveAt = now;
            PlayCue(nullptr);
        };
        const int tab = v.tab;
        const int target = tab ? std::min(v.seat, int(game->seats.size()) - 1) : 0;
        const bool seatsView = tab == 1 && !v.picking;
        const Figure* active = seat(target);
        const bool occupied = target < int(model.seats.size()) && !model.seats[target].empty();
        const bool accessory = target == 1;
        const std::string slotName = accessory ? "Item" : "Skylander";
        const Figure* item = seat(1);
        const auto configTeam = v.profile + "." + game->seats[target].id + "." + std::to_string(v.squad);
        auto teamKey = [](const Toy* t) -> std::string { return t ? ElementId(t->element) : ""; };
        auto pinned = [&](const Figure* f) {
            return f && f->toy && SettingGet(v.prefs, configTeam, teamKey(f->toy)) == f->file;
        };
        std::vector<const Figure*> team;
        for (auto& f : model.figures)
        {
            if (!f.toy || !SeatAccepts(game->seats[target], f) || model.Incompatible(f))
                continue;
            if (tab == 1 && !accessory && v.crewFromGuide && v.crewElement > 0 &&
                ElementId(f.toy->element) != std::array<const char*, 9>{ "", "water", "fire", "life", "magic", "tech",
                                                 "air", "undead", "earth" }[v.crewElement])
                continue;
            if (tab == 1 && !accessory && ((v.order == 1 && !f.favourite) || (v.order >= 2 && !pinned(&f))))
                continue;
            team.push_back(&f);
        }
        std::stable_sort(team.begin(), team.end(), [&](auto* a, auto* b) {
            if (a == active || b == active)
                return a == active && b != active;
            if (a->lastUsed != b->lastUsed)
                return a->lastUsed > b->lastUsed;
            if (a->favourite != b->favourite)
                return a->favourite;
            if (a->type != b->type)
                return a->type < b->type;
            if (a->file.size() != b->file.size())
                return a->file.size() < b->file.size();
            return a->file < b->file;
        });
        // Fold copies only in the picker. Collection and the files on disk stay independent.
        std::vector<const Figure*> alternatives;
        if (tab == 1 && v.picking)
        {
            std::vector<const Figure*> rows;
            for (auto* f : team)
            {
                auto it = std::find_if(rows.begin(), rows.end(),
                    [&](const Figure* row) { return GiantsCharacter(row->type) == GiantsCharacter(f->type); });
                if (it == rows.end())
                    rows.push_back(f);
                else if (v.selectedFile == f->file ||
                         (v.selectedFile.empty() && *it != active &&
                             SettingGet(v.prefs, v.profile, "pick" + std::to_string(GiantsCharacter(f->type))) ==
                                 f->file))
                    *it = f;
            }
            alternatives.swap(team);
            team.swap(rows);
        }
        if (tab == 1 && v.picking && !v.selectedFile.empty())
        {
            auto it = std::find_if(team.begin(), team.end(), [&](auto* f) { return f->file == v.selectedFile; });
            if (it != team.end())
                v.row = int(it - team.begin());
            v.selectedFile.clear();
        }
        if (v.items.empty() && game->seats.size() == 2)
            for (auto* t : cat.Accepted("giants"))
                if (SeatTakes(game->seats[1], *t))
                    v.items.push_back(t);
        if (v.roster.empty())
        {
            for (int type : { 107, 9, 112, 16, 19, 100, 32, 26 })
                if (auto* t = cat.Find(type); t && cat.Accepts("giants", type))
                    v.roster.push_back(t);
            for (auto* t : cat.Accepted("giants"))
                if (SeatTakes(game->seats[0], *t) && std::find(v.roster.begin(), v.roster.end(), t) == v.roster.end())
                    v.roster.push_back(t);
        }
        constexpr Element elements[] = { Element::None, Element::Water, Element::Fire, Element::Life, Element::Magic,
            Element::Tech, Element::Air, Element::Undead, Element::Earth };
        auto fullTeam = [&]() {
            for (int i = 1; i <= 8; i++)
            {
                auto name = SettingGet(v.prefs, configTeam, ElementId(elements[i]));
                if (name.empty() || !std::any_of(model.figures.begin(), model.figures.end(), [&](const auto& f) {
                        return f.file == name && f.toy && f.toy->element == elements[i] && !model.Incompatible(f);
                    }))
                    return false;
            }
            return true;
        };
        auto elementName = [](Element e) {
            std::string name = ElementId(e);
            if (!name.empty())
                name[0] = char(std::toupper(name[0]));
            return name;
        };
        if (tab != 2 || v.filters)
        {
            v.since = 0;
            v.held = false;
        }
        auto key = [&](ImGuiKey code, bool repeat = false) {
            return !v.searching && !v.teamOpen && !v.progressOpen && !m_pagesTaken && !m_backTaken &&
                   ImGui::IsKeyPressed(code, repeat);
        };
        const bool accept = key(ImGuiKey_GamepadFaceDown) || key(ImGuiKey_Enter);
        const bool west = key(ImGuiKey_GamepadFaceLeft) || key(ImGuiKey_X),
                   north = key(ImGuiKey_GamepadFaceUp) || key(ImGuiKey_Y);
        int dx = int(key(ImGuiKey_GamepadDpadRight, true) || key(ImGuiKey_RightArrow, true)) -
                 int(key(ImGuiKey_GamepadDpadLeft, true) || key(ImGuiKey_LeftArrow, true));
        int dy = int(key(ImGuiKey_GamepadDpadDown, true) || key(ImGuiKey_DownArrow, true)) -
                 int(key(ImGuiKey_GamepadDpadUp, true) || key(ImGuiKey_UpArrow, true));
        auto movie = [&](const Toy* t) {
#ifdef __ANDROID__
            if (!m_session.Running().empty() || savebackup::GameRunning(savebackup::Root("giants")) || m_launchPending)
                return Toast("Close Giants before playing a Soul Gem.");
            std::string slug;
            for (unsigned char ch : t->name)
                if (std::isalpha(ch))
                    slug += char(std::tolower(ch));
            const auto dir = artRoot / "theater", player = dir / "player";
            auto clip = dir / "clips" / (slug + ".mov");
            std::error_code ec;
            auto size = std::filesystem::file_size(clip, ec);
            auto index = savebackup::ReadFile(dir / "index");
            if (ec || size > 64000000 || size < 1000 || index.empty())
                return Toast("Movie unavailable on this install.");
            auto dest = player / "movies/atvinewlogo_640.mov";
            index += fmt::format("file\t{}\tmovies/atvinewlogo_640.mov\n", size);
            if (!savebackup::CopyFileAtomic(clip, dest) ||
                !savebackup::WriteFileAtomic(player / "gamedata.manifest", index.data(), index.size()))
                return Toast("Could not stage the movie.");
            // The viewer runs the original movie player with separate settings, saves and collection.
            auto text = [&](std::string file) { return datadir::Text(dir / file); };
            LauncherConfig cfg;
            cfg["video"] = { { "skip_intro_movies", "0" }, { "fps_limit", "60" }, { "fullscreen", "1" } };
            cfg["launcher"]["offline"] = "1";
            if (!SaveLauncherConfig(text("cinema.ini"), cfg))
                return Toast("Could not prepare cinema settings.");
            std::filesystem::create_directories(dir / "sandbox/Giants", ec);
            std::filesystem::create_directories(dir / "slots", ec);
            std::filesystem::create_directories(dir / "collection", ec);
            std::ofstream(dir / "commands.txt", std::ios::trunc);
            std::ofstream(dir / "movie.log", std::ios::trunc);
            androidapp::GameStart start;
            start.package = "org.arkeyan.game.giants";
            start.arguments = { datadir::Text(player) };
            start.exitFile = text("viewer.exited");
            start.environment = { "ARKEYAN_SETTINGS=" + text("cinema.ini"), "ARKEYAN_DATA=" + text("sandbox"),
                "ARKEYAN_SAVE_DIR=" + text("slots"), "ARKEYAN_LOG=" + text("movie.log"),
                "ARKEYAN_COLLECTION=" + text("collection"), "ARKEYAN_PRESS_FILE=" + text("commands.txt"),
                "ARKEYAN_ODIN_THEATER=" + text("movie.log") };
            StopCue();
            if (!androidapp::StartGame(start))
                Toast("Unable to open Giants movie player.");
#endif
        };
        if (v.recapOpen)
        {
            Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
            c.box(0, 0, 960, 540, navy);
            c.art(HandheldArt(datadir::Text(artRoot / "scenes/fullscreen_205.png")), 0, 0, 960, 540);
            c.box(71, 50, 818, 440, IM_COL32(3, 16, 37, 238), 22, edge);
            c.txt(480, 108, 31, "Portal Master's journal", gold, .5f);
            c.txt(480, 164, 18, "Last recorded progress   ·   " + ProfileName(m_profiles.Active()), ice, .5f, 717);
            auto text = SettingGet(
                v.prefs, v.profile, "last_session", "Play a chapter to record new stars, levels and upgrades here.");
            c.d->AddText(c.font, 23 * c.s, c.pt(134, 201), ink, text.c_str(), nullptr, 690 * c.s);
            c.txt(480, 390, 17, "Changes appear only after a clean exit and a verified match.", soft, .5f, 735);
            if (c.action(330, 419, 300, "B", "Back to Records", true) || accept)
                v.recapOpen = false;
            return;
        }
        if (v.panel)
        {
            Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
            auto drawImage = [&](const std::string& path, float x, float y, float w, float h, bool dark = false) {
                auto* a = HandheldArt(path, w > 300 ? 900 : 224);
                if (a && a->texture)
                    c.d->AddImage(Ref(a->texture), c.pt(x, y), c.pt(x + w, y + h), a->uv0, a->uv1,
                        dark ? IM_COL32(10, 25, 46, 230) : 0xffffffff);
            };
            auto scenePath = [&](int scene) {
                return datadir::Text(artRoot / "scenes" / fmt::format("fullscreen_{:03}.png", scene));
            };
            RefreshProgress();
            constexpr int chapters[] = { 213, 214, 201, 205, 208, 209, 210, 206, 215, 212, 203, 200, 204, 202, 207,
                211 };
            if (v.chapterTitles[0].empty())
            {
                auto levels = savebackup::ReadFile(datadir::Game("giants") / "levels.json");
                for (int i = 0; i < 16; i++)
                {
                    auto key = fmt::format("level_{}", chapters[i]);
                    auto pos = levels.find("\"" + key);
                    if (pos != std::string::npos)
                        key = levels.substr(pos + 1, levels.find('"', pos + 1) - pos - 1);
                    v.chapterTitles[i] = discordpresence::LevelName(levels, key, "en");
                }
            }
            auto openGuide = [&](int page) {
                v.panel = page;
                v.search.clear();
                v.filter = 0;
                v.museumCard = 0;
            };
            c.box(0, 0, 960, 540, navy);
            drawImage(scenePath(v.panel == 1 ? chapters[v.chapterCard] : 202), 0, 0, 960, 540);
            c.box(0, 0, 960, 540, IM_COL32(3, 14, 36, 202));
            c.box(0, 0, 960, 70, navy);
            auto achievement = [&](int id) -> const AchievementRow* {
                for (const auto& row : m_progress.rows)
                    if (row.id == unsigned(id))
                        return &row;
                return nullptr;
            };
            auto earned = [&](int id) {
                auto* row = achievement(id);
                return row && row->unlocked;
            };
            // Chapter completion awards begin with Rumbletown. The last is the story ending.
            auto completed = [&](int index) {
                return index >= 2 && (earned(198 + index) || (index == 15 && earned(214)));
            };
            if (v.panel == 1 && v.chapterOpen)
            {
                const int i = v.chapterCard, slot = v.storySlot < 0 ? v.latestStory : v.storySlot;
                const auto& save = v.story[slot];
                const bool valid = save.readable && !save.empty && !(v.storySlot < 0 && (v.ambiguous || v.saveError));
                unsigned marks = valid ? giants_saves::Story::stars(save.flags[i]) : 0;
                if (c.action(194, 12, 115, "B", "Back"))
                    v.chapterOpen = false;
                c.txt(334, 33, 23, v.chapterTitles[i], gold, 0, 572);
                c.box(29, 90, 448, 356, navy, 14, edge);
                c.txt(49, 122, 22, valid ? fmt::format("Slot {}   ·   From save", slot + 1)
                                     : v.noSaveFiles ? "No campaign yet"
                                     : v.storySlot < 0 && v.ambiguous ? "Choose a slot in Guide"
                                     : "No verified star data",
                    ice);
                const char* labels[] = { "Story", "Dares", "Collections" };
                const char* goals[] = { "Finish the chapter.", "Complete all four chapter dares.",
                    "Meet the chapter collection goals." };
                for (int k = 0; k < 3; k++)
                {
                    float y = 176 + 71 * k;
                    c.txt(51, y, 20, labels[k], ink);
                    c.txt(451, y, 17,
                        !valid               ? "Unknown"
                        : (marks & (1 << k)) ? "Earned"
                                             : "Open",
                        marks & (1 << k) ? gold : soft, 1);
                    c.txt(51, y + 27, 16, goals[k], soft, 0, 392);
                }
                c.txt(50, 396, 16, "Individual pickups and gate locations are unverified.", soft, 0, 398);
                c.txt(50, 422, 16,
                    valid ? fmt::format("Read {}s ago   ·   Manual marks stay separate", (now - v.lastRead) / 1000)
                          : "Manual marks stay separate from game progress.", soft, 0,
                    391);
                c.box(493, 90, 436, 356, navy, 14, edge);
                c.txt(519, 124, 22, "Prepare the crew", gold);
                c.txt(519, 155, 16, "Pick an element to see who can help.", soft);
                v.elementGoal = (v.elementGoal + dx + 4 * dy + 16) % 8;
                for (int n = 0; n < 8; n++)
                {
                    float x = 510 + 100 * (n % 4), y = 185 + 98 * (n / 4);
                    auto e = elements[n + 1];
                    c.box(x, y, 94, 90, IM_COL32(22, 49, 80, 220), 10, n == v.elementGoal ? gold : edge, 2);
                    c.art(HandheldArt(ElementIconPath("giants", e), 112), x + 20, y + 3, 53, 53);
                    c.txt(x + 47, y + 70, 16, elementName(e), ink, .5f, 88);
                    if (c.hit(x, y, 94, 90))
                        v.elementGoal = n;
                }
                int found = 0;
                for (auto& f : model.figures)
                    if (f.toy && f.toy->element == elements[1 + v.elementGoal] && SeatAccepts(game->seats[0], f) &&
                        !model.Incompatible(f))
                        found++;
                c.txt(707, 405, 18, fmt::format("{}   ·   {} owned", elementName(elements[v.elementGoal + 1]), found),
                    ice, .5f);
                if (c.action(28, 469, 448, "Y", "My checklist") || north)
                {
                    v.chapterOpen = false;
                    v.checklist = true;
                }
                if (c.action(494, 469, 436, "A", "Choose from Lineup", true) || accept)
                {
                    v.crewFromGuide = v.picking = true;
                    v.returnChapter = tab;
                    v.panel = 0;
                    v.chapterOpen = false;
                    v.order = 0;
                    v.row = 0;
                    v.seat = 0;
                    v.tab = 1;
                    v.crewElement = v.elementGoal + 1;
                    v.selectedFile.clear();
                }
                return;
            }
            if (c.action(21, 13, 113, "B", "Back"))
            {
                v.panel = v.panel == 5 ? 1 : 0;
                return;
            }
            const char* pages[] = { "Campaign", "Museum", "Soul Gems", "Records" };
            c.txt(166, 34, 16, "LB", soft, .5);
            c.txt(925, 34, 16, "RB", soft, .5);
            for (int i = 0; i < 4; i++)
            {
                float x = 191 + i * 178;
                c.txt(x + 84, 34, 22, pages[i], (v.panel - 1) % 4 == i ? gold : soft, .5, 157);
                if ((v.panel - 1) % 4 == i)
                    c.box(x + 18, 63, 132, 4, gold, 2);
                if (c.hit(x, 5, 167, 57))
                {
                    openGuide(i + 1);
                    return;
                }
            }
            if (v.panel == 5)
            {
                c.txt(37, 105, 24, "Collection milestones", gold);
                c.txt(925, 105, 16, "From Giants achievements", soft, 1);
                for (int i = 0; i < 4; i++)
                {
                    auto* row = achievement(238 + i);
                    if (!row)
                        continue;
                    float y = 140 + 82 * i;
                    c.box(36, y, 888, 73, navy, 9, row->unlocked ? gold : edge);
                    c.art(AchievementIcon(row->image), 46, y + 6, 60, 60);
                    c.txt(128, y + 23, 20, row->name, ink, 0, 576);
                    c.txt(128, y + 50, 17, row->description, soft, 0, 601);
                    c.txt(902, y + 36, 18, row->unlocked ? "Earned" : "Not earned", row->unlocked ? gold : ice, 1, 165);
                }
                if (c.action(36, 475, 260, "B", "Chapters") || key(ImGuiKey_GamepadStart))
                    v.panel = 1;
                return;
            }
            if (v.panel == 1)
            {
                int& current = v.chapterCard;
                current = std::clamp(current + dx + 4 * dy, 0, 15);
                const int slot = v.storySlot < 0 ? v.latestStory : v.storySlot;
                const bool tied = v.storySlot < 0 && v.ambiguous;
                const auto save = tied || (v.storySlot < 0 && v.saveError) ? giants_saves::Story{} : v.story[slot];
                const bool manual = v.checklist;
                auto marksFor = [&](int i) {
                    if (manual)
                        return unsigned(SettingInt(v.prefs, v.profile, fmt::format("chapter{}", chapters[i]), 0)) & 7u;
                    return giants_saves::Story::stars(save.flags[i]);
                };
                c.txt(32, 104, 23, "Story chapters", gold);
                int total = 0;
                for (int i = 0; i < 16; ++i)
                    total += std::popcount(marksFor(i));
                auto summary = manual           ? fmt::format("{} / 48 marked", total)
                               : v.noSaveFiles  ? "No saves yet"
                               : tied           ? "Matching save times"
                               : !save.readable ? "Slot unavailable"
                               : save.empty     ? "Empty slot"
                                                : fmt::format("{} / 48 stars", total);
                c.txt(510, 104, 18, summary, gold, 1, 258);
                auto slotLabel = tied
                                     ? std::string("Choose slot")
                                     : fmt::format("Slot {}   ·   {}", slot + 1, v.storySlot < 0 ? "Auto" : "Selected");
                if (v.noSaveFiles && !manual)
                    c.txt(141, 473, 18, "No slot selected", soft, .5f, 208);
                else if (c.action(32, 451, 219, manual ? "L3" : "X", manual ? "Read save" : slotLabel) ||
                    (manual ? key(ImGuiKey_GamepadL3) : west))
                {
                    if (manual)
                        v.checklist = false;
                    else
                        v.storySlot = giants_saves::nextSlot(v.storySlot);
                }
                if (c.action(263, 451, 246, "Start", "Milestones") || key(ImGuiKey_GamepadStart))
                {
                    v.panel = 5;
                    return;
                }
                for (int i = 0; i < 16; i++)
                {
                    float x = 32 + i % 4 * 121, y = 136 + i / 4 * 80;
                    c.box(x - 3, y - 3, 114, 69, i == current ? gold : edge, 6);
                    drawImage(scenePath(chapters[i]), x, y, 108, 63);
                    c.box(x, y + 33, 37, 30, navy, 4);
                    c.txt(x + 18, y + 48, 17, std::to_string(i + 1), ink, .5);
                    if (manual || save.readable)
                    {
                        c.box(x + 45, y + 39, 60, 22, navy, 5);
                        for (int star = 0; star < 3; ++star)
                            c.d->AddCircleFilled(c.pt(x + 57 + 18 * star, y + 50), 5 * c.s,
                                (marksFor(i) & (1u << star)) ? gold : IM_COL32(85, 105, 127, 255));
                    }
                    else if (completed(i) || v.visited.count(chapters[i]))
                    {
                        c.box(x + 75, y + 39, 31, 22, navy, 4);
                        c.txt(x + 90, y + 50, 15,
                            completed(i)             ? "Done"
                            : chapters[i] == v.scene ? "Last"
                                                     : "Seen",
                            completed(i) ? gold : ice, .5, 28);
                    }
                    if (c.hit(x, y, 108, 63))
                        current = i;
                }
                int scene = chapters[current];
                c.box(535, 90, 398, 372, navy, 14, edge);
                drawImage(scenePath(scene), 548, 102, 372, 121);
                c.box(548, 160, 372, 63, IM_COL32(2, 13, 32, 207), 3);
                c.txt(558, 178, 21, v.chapterTitles[current], gold, 0, 350);
                auto status = !manual && save.readable ? fmt::format("Slot {}   ·   {}", slot + 1,
                                                             save.empty              ? "Empty"
                                                             : marksFor(current) & 1 ? "Story complete"
                                                                                     : "Story incomplete")
                              : completed(current)     ? "Completed in Giants"
                              : scene == v.scene       ? "Last played   ·   " + v.recentSlot
                              : v.visited.count(scene) ? "Visited"
                                                       : "Chapter " + std::to_string(current + 1);
                c.txt(558, 207, 15, status, ice, 0, 344);
                if (auto* challenge = achievement(220 + current))
                {
                    c.art(AchievementIcon(challenge->image), 552, 238, 52, 52);
                    c.txt(614, 245, 17, challenge->name, ink, 0, 204);
                    c.txt(914, 245, 15, challenge->unlocked ? "Earned" : "Locked", challenge->unlocked ? gold : soft, 1,
                        91);
                    if (c.hit(548, 231, 375, 101) || key(ImGuiKey_GamepadR3))
                        v.hintFor = v.hintFor == current ? -1 : current;
                    auto desc = challenge->description;
                    if (auto divider = desc.find(" - "); divider != std::string::npos)
                        desc.erase(0, divider + 3);
                    if (!challenge->unlocked && v.hintFor != current)
                        desc = "R3   Show achievement hint";
                    c.d->PushClipRect(c.pt(610, 259), c.pt(919, 334), true);
                    c.d->AddText(c.font, 19 * c.s, c.pt(614, 262), soft, desc.c_str(), nullptr, 302 * c.s);
                    c.d->PopClipRect();
                }
                const auto keyName = fmt::format("chapter{}", scene);
                auto marks = marksFor(current);
                c.txt(556, 350, 16,
                    manual           ? "My checklist   ·   manual"
                    : v.noSaveFiles  ? "Start a campaign to track stars"
                    : tied           ? "Choose which slot to display"
                    : !save.readable ? "Unable to read this save"
                    : save.empty     ? "No campaign yet"
                                     : fmt::format("From save    ·    {} / 4 dares complete",
                                           std::popcount(save.flags[current] & 0x3c0u)),
                    soft);
                const char* obj[] = { "Story", "Dares", "Collections" };
                for (int i = 0; i < 3; i++)
                {
                    float x = 554 + i * 122;
                    c.box(x, 368, 114, 55, marks & (1 << i) ? gold : IM_COL32(27, 56, 91, 255), 9, edge);
                    c.txt(x + 57, 395, 16, obj[i], marks & (1 << i) ? navy : ink, .5, 105);
                    if (manual && (c.hit(x, 368, 114, 55) || (i == 0 ? accept : i == 1 ? west : north)))
                    {
                        v.prefs[v.profile][keyName] = std::to_string(marks ^ (1 << i));
                        if (!SaveHandheld())
                            Toast("Could not save checklist.");
                    }
                }
                c.txt(734, 442, 15,
                    manual           ? "Only changes the checklist"
                    : v.noSaveFiles  ? "Giants creates your save in game"
                    : tied           ? "Use X to select a slot"
                    : !save.readable ? "Check Saves for details"
                                     : fmt::format("{} / 3 stars earned", std::popcount(marks)),
                    ice, .5);
                if (manual)
                    c.txt(35, 513, 17, "A  Story    X  Dares    Y  Collections", ink);
                else
                {
                    if (c.action(32, 496, 219, "A", "Chapter guide") || accept)
                        v.chapterOpen = true;
                    if (c.action(263, 496, 246, "Y", "My checklist") || north)
                        v.checklist = true;
                }
                if (c.action(537, 479, 187, "LT", "Saves") || key(ImGuiKey_GamepadL2))
                {
                    v.panel = 0;
                    ShowGameTab(GameTab::Manage, GameSection::Saves);
                    GoTo(Page::GameSettings);
                }
                if (c.action(735, 479, 195, "RT", v.noSaveFiles || save.empty ? "Play" : "Continue", true) || key(ImGuiKey_GamepadR2))
                {
                    v.panel = 0;
                    if (!m_session.Running().empty())
                        m_session.Show();
                    else
                        PlayNow();
                }
                return;
            }
            bool theater = v.panel == 3, records = v.panel == 4;
            auto normalize = [](std::string_view name) {
                std::string out;
                for (unsigned char letter : name)
                    if (std::isalnum(letter) || letter >= 128)
                        out.push_back(char(std::tolower(letter)));
                return out;
            };
            if (v.searching && ui::BeginModal("##guideSearch", "Find a Skylander", &v.searching, ui::ModalSize::Medium))
            {
                ui::TextFieldOptions opt;
                opt.hint = "Name or edition";
                opt.width = ImGui::GetContentRegionAvail().x;
                ui::TextField("##filter", v.query, sizeof(v.query), opt);
                ui::Text(ui::TextStyle::Body, "D-pad opens the controller keyboard.", 0x73EBFA);
                auto result = ui::ModalActions(&v.searching, "Search", "Cancel");
                ui::EndModal();
                if (result == ui::ModalResult::Confirm)
                {
                    v.search = normalize(v.query);
                    v.museumCard = 0;
                }
            }
            if (c.action(152, 477, 238, "Y", v.search.empty() ? "Search" : "Clear · " + v.search) || north)
            {
                if (!v.search.empty())
                {
                    v.search.clear();
                    v.museumCard = 0;
                }
                else
                {
                    v.query[0] = 0;
                    v.searching = true;
                }
                return;
            }
            auto matches = [&](const Toy* t, const Figure* f) {
                if (v.search.empty() || normalize(t->name).find(v.search) != std::string::npos)
                    return true;
                if (f)
                    return normalize(f->DisplayName() + " " + f->file).find(v.search) != std::string::npos;
                for (auto& figure : model.figures)
                    if (figure.toy == t && normalize(figure.DisplayName()).find(v.search) != std::string::npos)
                        return true;
                return false;
            };
            std::vector<const Toy*> members;
            std::vector<const Figure*> owned;
            auto uses = [](const Figure* f) {
                int n = 0;
                for (auto& g : f->uses)
                    if (g.game == "giants")
                        n += g.uses;
                return n;
            };
            auto copies = [&](const Toy* t) {
                return int(
                    std::count_if(model.figures.begin(), model.figures.end(), [&](auto& f) { return f.toy == t; }));
            };
            if (records)
            {
                for (auto& f : model.figures)
                    if (f.toy && cat.Accepts("giants", f.toy->type) && (!v.filter || copies(f.toy) > 1) &&
                        matches(f.toy, &f))
                        owned.push_back(&f);
                std::stable_sort(owned.begin(), owned.end(), [&](auto* a, auto* b) { return uses(a) > uses(b); });
                for (auto* f : owned)
                    members.push_back(f->toy);
            }
            else
            {
                for (auto* t : v.roster)
                {
                    if (!matches(t, nullptr))
                        continue;
                    if (!theater && v.ownership && ((v.ownership == 1) != (copies(t) > 0)))
                        continue;
                    if (theater && (t->type == 28 || t->type > 115))
                        continue;
                    if (v.filter && t->element != elements[v.filter])
                        continue;
                    members.push_back(t);
                }
            }
            auto change = [&](int delta) {
                int n = records ? 2 : 9;
                v.filter = (v.filter + delta + n) % n;
                v.museumCard = 0;
            };
            if (c.action(30, 88, 120, "LT", "Prev") || key(ImGuiKey_GamepadL2))
                change(-1);
            if (c.action(393, 88, 120, "RT", "Next") || key(ImGuiKey_GamepadR2))
                change(1);
            c.txt(270, 109, 19,
                records    ? (v.filter ? "Duplicates" : "All figures")
                : v.filter ? elementName(elements[v.filter])
                           : "All elements",
                ice, .5, 220);
            if (!theater && !records)
            {
                const char* filterNames[] = { "All figures", "Owned", "Missing" };
                if (c.action(555, 83, 360, "X", filterNames[v.ownership]) || west)
                {
                    v.ownership = (v.ownership + 1) % 3;
                    v.museumCard = 0;
                    return;
                }
            }
            if (records && (c.action(555, 83, 360, "X", "Last session") || west))
            {
                v.recapOpen = true;
                return;
            }
            int n = int(members.size());
            if (!n)
            {
                c.txt(480, 264, 24, records ? "No matching figures" : "No matches", ink, .5);
                return;
            }
            int& sel = v.museumCard;
            sel = std::clamp(sel + dx + dy * (records ? 1 : 4), 0, n - 1);
            int per = records ? 5 : 12;
            auto* t = members[sel];
            auto find = [&](const Toy* member) -> const Figure* {
                if (active && active->toy == member)
                    return active;
                for (auto& f : model.figures)
                    if (f.toy == member)
                        return &f;
                return nullptr;
            };
            auto* f = records ? owned[sel] : find(t);
            for (int i = sel / per * per; i < std::min(n, (sel / per + 1) * per); i++)
            {
                auto* m = members[i];
                auto* entry = records ? owned[i] : find(m);
                float x = 30 + (records ? 0 : i % 4 * 123), y = 149 + (records ? i % 5 * 60 : i % 12 / 4 * 102);
                float w = records ? 484 : 115, h = records ? 53 : 94;
                c.box(x, y, w, h, sel == i ? IM_COL32(43, 57, 65, 246) : navy, 9, sel == i ? gold : edge,
                    sel == i ? 3 : 1);
                auto* a = HandheldArt(PortraitPath("giants", *m, entry ? entry->variant : 0), 224);
                if (records)
                {
                    c.art(a, x + 6, y + 3, 47, 47);
                    c.txt(x + 63, y + 17, 17, entry->DisplayName(), ink, 0, 267);
                    c.txt(x + 63, y + 38, 14, entry->file, soft, 0, 266);
                    c.txt(x + w - 12, y + 26, 16, fmt::format("{} uses", uses(entry)), ice, 1, 132);
                }
                else
                {
                    if (!entry && !theater)
                    {
                        auto path = BestPicturePath("giants", *m, 0);
                        auto* pic = HandheldArt(path, 144);
                        if (pic && pic->texture)
                        {
                            float wide = std::min(94.f, 63.f * pic->aspect), high = wide / std::max(.1f, pic->aspect);
                            c.d->AddImage(Ref(pic->texture), c.pt(x + 57 - wide / 2, y + 36 - high / 2),
                                c.pt(x + 57 + wide / 2, y + 36 + high / 2), pic->uv0, pic->uv1,
                                IM_COL32(64, 88, 114, 255));
                        }
                    }
                    else
                        c.art(a, x + 20, y + 3, 75, 66);
                    c.txt(x + 57, y + 79, 15, m->name, entry || theater ? ink : soft, .5, 104);
                }
                if (c.hit(x, y, w, h))
                    sel = i;
            }
            const bool museum = !theater && !records;
            c.box(545, museum || records ? 135 : 91, 386, museum || records ? 317 : 361, navy, 15, edge);
            c.txt(738, museum || records ? 158 : 120, 23, f && !theater ? f->DisplayName() : t->name, gold, .5, 350);
            const int variant = f && !theater ? f->variant : 0;
            if (!IdlePreview(t, variant, c.pt(museum || records ? 604 : 576, museum || records ? 163 : 116),
                    (records     ? 235
                        : museum ? 267
                                 : 323) *
                        c.s,
                    f && !theater ? figures::HatFor(f->stats, "giants") : 0,
                    f && !theater ? GiantsPortal::loadout(f->stats) : 0))
                c.art(HandheldArt(BestPicturePath("giants", *t, variant), 900), 576, museum ? 178 : 152, 323,
                    museum ? 199 : 230);
            if (records && f)
            {
                auto section = v.profile + ".history." + journalKey(*f);
                auto first = SettingGet(v.prefs, section, "first", "");
                auto latest = SettingGet(v.prefs, section, "latest", "");
                c.txt(739, 359, 16, first.empty() ? "No session recorded yet" : "First recorded here   ·   " + first,
                    soft, .5f, 352);
                c.txt(
                    739, 385, 17, latest.empty() ? fmt::format("{} uses in Giants", uses(f)) : latest, gold, .5f, 352);
                c.txt(739, 419, 17,
                    fmt::format("Lv {}   ·   {} gold   ·   {}", std::min(15, f->level), f->stats.gold,
                        FormatPlayTime(f->stats.playSeconds)),
                    ice, .5f, 357);
            }
            else if (theater)
            {
                bool bought = false;
                for (auto& figure : model.figures)
                    if (figure.toy == t && (figure.stats.upgrades & (1 << 9)))
                        bought = true;
                c.txt(738, 394, 18, bought ? "Soul Gem ability owned" : "Soul Gem ability not owned", ice, .5, 358);
                bool confirmed =
                    earned(238) && (std::string_view(t->name) == "Tree Rex" || std::string_view(t->name) == "Jet-Vac");
                c.txt(738, 424, 15, confirmed ? "Gem found   ·   Soul Surfer" : "Original disc movie   ·   B to close",
                    soft, .5);
            }
            else
            {
                c.txt(738, 390, 18,
                    f ? fmt::format("Level {}   ·   {} gold   ·   {} {}", std::min(f->level, 15), f->stats.gold,
                            copies(t), copies(t) == 1 ? "copy" : "copies")
                      : "Missing from collection",
                    ice, .5, 348);
                c.txt(738, 423, 16,
                    f ? fmt::format("{} played   ·   {} uses in Giants", FormatPlayTime(f->stats.playSeconds), uses(f))
                      : elementName(t->element),
                    soft, .5, 351);
            }
            if (c.action(30, 476, 115, "<", "Prev") || key(ImGuiKey_GamepadL3))
                sel = ((sel / per + (n + per - 1) / per - 1) % ((n + per - 1) / per)) * per;
            c.txt(
                270, 461, 14, fmt::format("{} / {}   ·   {} results", sel / per + 1, (n + per - 1) / per, n), ice, .5);
            if (c.action(394, 476, 120, ">", "Next") || key(ImGuiKey_GamepadR3))
                sel = sel / per * per + per >= n ? 0 : sel / per * per + per;
            bool hats = museum && (c.action(546, 476, 157, "Start", "Hats") || key(ImGuiKey_GamepadStart));
            if (hats ||
                c.action(museum ? 712 : 546, 476, museum ? 219 : 385, "A",
                    theater   ? "Play movie"
                    : records ? "Manage figure"
                              : "Collection",
                    true) ||
                accept)
            {
                if (theater)
                    movie(t);
                else if (records && f)
                {
                    v.panel = 0;
                    cp.OpenFigure(f->path);
                    GoTo(Page::Collection);
                }
                else
                {
                    v.panel = 0;
                    v.tab = 2;
                    v.priorTab = 0;
                    v.fromMuseum = true;
                    v.requestHats = hats;
                    v.seat = 0;
                    v.filters = false;
                    v.element = 0;
                    v.shelf = 0;
                    v.prefs[v.profile]["shelf"] = "0";
                    v.saveAt = now + 1;
                    v.card = int(std::find(v.roster.begin(), v.roster.end(), t) - v.roster.begin());
                }
            }
            return;
        }
        int inspectMove = v.inspect ? dy : 0;
        const int inspectAcross = v.inspect ? dx : 0;
        constexpr const char* shelfNames[] = { "All figures", "Owned", "Missing", "Favorites", "Played", "Level 15",
            "Upgrades left", "Special editions" };
        if (v.shelfOpen)
        {
            Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
            c.box(0, 0, 960, 540, navy);
            c.txt(480, 58, 30, "Browse your collection", gold, .5f);
            c.txt(480, 101, 18, "Select a shelf, then narrow it by element.", soft, .5f);
            v.facet = (v.facet + dx + 2 * dy + 16) % 8;
            auto apply = [&](int i) {
                v.shelf = i;
                v.card = 0;
                v.filters = false;
                v.shelfOpen = false;
                v.prefs[v.profile]["shelf"] = std::to_string(i);
                v.saveAt = now + 100;
            };
            for (int i = 0; i < 8; i++)
            {
                float x = 131 + 356 * (i % 2), y = 146 + 65 * (i / 2);
                if (c.action(x, y, 337, i == v.shelf ? "+" : " ", shelfNames[i], i == v.facet))
                {
                    apply(i);
                    return;
                }
            }
            if (c.action(131, 445, 150, "B", "Cancel"))
                v.shelfOpen = false;
            if (c.action(308, 445, 249, "X", "Clear all") || west)
            {
                v.element = 0;
                apply(0);
            }
            else if (c.action(584, 445, 239, "A", "Show shelf", true) || accept)
                apply(v.facet);
            return;
        }
        if (v.inspect)
            dx = dy = 0;
        auto changeSeat = [&](int to) {
            v.seat = (to + 2) % 2;
            v.row = 0;
            if (v.seat == 1 || accessory)
            {
                v.element = 0;
                v.card = 0;
            }
            v.filters = false;
            v.wheelConfirm = false;
            v.selectedFile.clear();
        };
        auto changeOrder = [&](int to) {
            v.order = (to + 5) % 5;
            if (v.order >= 2)
                v.squad = v.order - 2;
            v.row = 0;
            v.wheelConfirm = false;
        };
        auto teamName = [&](int n) {
            const auto section = v.profile + "." + game->seats[target].id + "." + std::to_string(n);
            return SettingGet(v.prefs, section, "name", fmt::format("Team {}", n + 1));
        };
        if (!v.inspect && !accessory && tab == 2 && key(ImGuiKey_GamepadBack))
        {
            v.progressElement = v.element;
            v.progressOpen = true;
        }
        if (v.progressOpen)
        {
            if (ui::BeginModal("##completion", "Giants collection", &v.progressOpen, ui::ModalSize::Large))
            {
                struct Totals
                {
                    int toys = 0, owned = 0, editions = 0, found = 0;
                };
                Totals total[9]{};
                std::vector<std::pair<std::string, int>> missing;
                int index = 0;
                for (auto* member : v.roster)
                {
                    auto versions = cat.VersionsFor("giants", *member);
                    std::vector<bool> seen(versions.size() + 1);
                    for (const auto& f : model.figures)
                    {
                        if (f.toy != member || model.Incompatible(f))
                            continue;
                        const auto reading = cat.Read("giants", member, f.variant);
                        size_t pick = 0;
                        for (size_t i = 0; i < versions.size(); i++)
                        {
                            auto* edition = versions[i];
                            if (edition->sameTag ? f.edition == edition->name
                                                 : reading.seen && edition->id == reading.seen->id)
                            {
                                pick = i + 1;
                                break;
                            }
                        }
                        seen[pick] = true;
                    }
                    int have = int(std::count(seen.begin(), seen.end(), true));
                    for (int i = 0; i < 9; i++)
                        if (!i || elements[i] == member->element)
                        {
                            auto& t = total[i];
                            t.toys++;
                            t.owned += have > 0;
                            t.editions += int(seen.size());
                            t.found += have;
                        }
                    if (v.progressElement && member->element != elements[v.progressElement])
                        continue;
                    for (size_t j = 0; j < seen.size(); j++)
                        if (!seen[j])
                            missing.emplace_back(j ? versions[j - 1]->name : member->name, index);
                    ++index;
                }
                auto& t = total[v.progressElement];
                ui::Text(ui::TextStyle::Title,
                    fmt::format("{} / {} Skylanders     ·     {} / {} editions", t.owned, t.toys, t.found, t.editions)
                        .c_str(),
                    0xFFCF52);
                ui::ProgressBar(t.editions ? float(t.found) / t.editions : 0);
                ui::BeginRoomyChild(
                    "##elements", { ImGui::GetContentRegionAvail().x * .51f, 355 }, ImGuiChildFlags_NavFlattened);
                for (int i = 0; i < 9; i++)
                {
                    auto& e = total[i];
                    auto label = fmt::format("{}     {}/{}     ·     {}/{} editions",
                        i ? elementName(elements[i]) : "All", e.owned, e.toys, e.found, e.editions);
                    ui::ListRowOptions opts;
                    opts.selected = i == v.progressElement;
                    if (ui::ListRow(label.c_str(), opts))
                        v.progressElement = i;
                }
                ui::EndRoomyChild();
                ImGui::SameLine();
                ui::BeginRoomyChild("##missing", { 0, 355 }, ImGuiChildFlags_NavFlattened);
                ui::Text(ui::TextStyle::Body, fmt::format("Missing editions  ·  {}", missing.size()).c_str(), 0x73EBFA);
                int jump = -1, row = 0;
                for (auto& [name, card] : missing)
                {
                    ImGui::PushID(row++);
                    if (ui::ListRow(name.c_str(), {}))
                        jump = card;
                    ImGui::PopID();
                }
                if (missing.empty())
                    ui::Text(ui::TextStyle::Body, "Complete!");
                ui::EndRoomyChild();
                if (jump >= 0)
                {
                    v.element = v.progressElement;
                    v.filters = false;
                    v.card = jump;
                    v.progressOpen = false;
                    ImGui::CloseCurrentPopup();
                }
                auto result = ui::ModalActions(&v.progressOpen, "Browse", "Back");
                ui::EndModal();
                if (result == ui::ModalResult::Confirm)
                {
                    v.element = v.progressElement;
                    v.card = 0;
                    v.filters = false;
                }
            }
        }
        if (v.teamOpen)
        {
            if (ui::BeginModal("##teamNames", "My teams", &v.teamOpen, ui::ModalSize::Medium))
            {
                ui::Text(ui::TextStyle::Body,
                    "One Skylander per element", 0x73EBFA);
                for (int i = 0; i < 3; i++)
                {
                    ImGui::PushID(i);
                    ui::TextFieldOptions opt;
                    opt.width = ImGui::GetContentRegionAvail().x - 160;
                    opt.hint = "Team name";
                    ui::TextField("##name", v.teamNames[i], sizeof(v.teamNames[i]), opt);
                    ImGui::SameLine();
                    if (ui::Button(v.squad == i ? "Selected" : "Select"))
                    {
                        changeOrder(i + 2);
                    }
                    ImGui::PopID();
                }
                auto result = ui::ModalActions(&v.teamOpen, "Save names", "Back");
                ui::EndModal();
                if (result == ui::ModalResult::Confirm)
                {
                    for (int i = 0; i < 3; i++)
                    {
                        auto name = profiles::CleanName(v.teamNames[i]);
                        auto& section = v.prefs[v.profile + "." + game->seats[target].id + "." + std::to_string(i)];
                        if (name.empty())
                            section.erase("name");
                        else
                            section["name"] = name;
                    }
                    v.saveAt = now;
                }
            }
        }
        if (tab == 1 && !accessory && (v.portrait || v.wheelConfirm))
        {
            Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
            const auto& seatId = game->seats[target].id;
            const auto owner = v.profile + "." + seatId;
            std::array<const Figure*, 8> members{};
            std::vector<WheelPlace> proposed(8);
            auto findCopy = [&](const std::string& file) -> const Figure* {
                for (auto& f : model.figures)
                    if (f.file == file)
                        return &f;
                return nullptr;
            };
            int occupied = 0;
            for (int i = 0; i < 8; i++)
            {
                auto* f = findCopy(SettingGet(v.prefs, configTeam, ElementId(elements[i + 1])));
                if (f && f->toy && SeatAccepts(game->seats[target], *f) && f->toy->element == elements[i + 1] &&
                    !model.Incompatible(*f) && f->state != figures::AreaState::Damaged)
                {
                    members[i] = f;
                    proposed[i] = { f->file, true };
                    occupied++;
                }
            }
            c.box(0, 0, 960, 540, navy);
            c.art(HandheldArt(datadir::Text(artRoot / "scenes/fullscreen_213.png")), 0, 0, 960, 540);
            c.box(0, 0, 960, 540, IM_COL32(4, 14, 35, 162));
            c.box(0, 0, 960, 74, navy);
            if (c.action(188, 15, 118, "B", "Back"))
            {
                if (v.wheelConfirm)
                    v.wheelConfirm = false;
                else
                    v.portrait = false;
                return;
            }
            c.txt(331, 36, 24, teamName(v.squad), gold, 0, 350);
            c.txt(923, 36, 18, fmt::format("{} / 8 elements", occupied), ice, 1);
            if (v.wheelConfirm)
            {
                auto same = [](const auto& a, const auto& b) {
                    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](auto& a, auto& b) {
                        return a.file == b.file && a.pinned == b.pinned;
                    });
                };
                auto readable = [&](const WheelPlace& place) {
                    auto* f = findCopy(place.file);
                    if (!f)
                        return std::string(place.file.empty() ? "Open" : "Missing file");
                    return f->DisplayName() +
                           (f->serial.size() >= 4 ? "  #" + f->serial.substr(f->serial.size() - 4) : "");
                };
                const auto& next = v.undoWheel ? v.priorWheel : proposed;
                if (v.comparedWheel.size() != 8 || next.size() != 8)
                {
                    v.wheelConfirm = false;
                    return;
                }
                c.box(31, 87, 898, 357, navy, 12, edge);
                c.txt(52, 112, 17, "Position", ice);
                c.txt(251, 112, 17, "Current wheel", ice);
                c.txt(590, 112, 17, v.undoWheel ? "Restore previous" : "Apply team", gold);
                for (int i = 0; i < 8; i++)
                {
                    float y = 154 + 36 * i;
                    c.art(HandheldArt(ElementIconPath("giants", elements[i + 1]), 112), 48, y - 15, 30, 30);
                    c.txt(89, y, 16, fmt::format("{}   {}", i + 1, elementName(elements[i + 1])), ink);
                    c.txt(251, y, 17, readable(v.comparedWheel[i]), soft, 0, 310);
                    c.txt(590, y, 17, readable(next[i]), next[i].file == v.comparedWheel[i].file ? ink : gold, 0, 302);
                }
                c.txt(41, 489, 17, "Open spots may fill from Recent.", soft, 0, 582);
                if (c.action(651, 468, 278, "A", v.undoWheel ? "Confirm undo" : "Apply wheel", true) || accept ||
                    key(ImGuiKey_GamepadBack))
                {
                    const auto current = GetWheel("giants", seatId);
                    if (!m_session.Running().empty() || !model.CanEditSeats() || OnlineSessionRunning() ||
                        m_online.launched)
                        Toast("Close Giants before changing the wheel.");
                    else if (!same(current, v.comparedWheel) ||
                             (v.undoWheel && (owner != v.wheelOwner || !same(v.appliedWheel, current))))
                        Toast("Wheel changed. Nothing was overwritten.");
                    else if (!occupied && !v.undoWheel)
                        Toast("Pin a Skylander first.");
                    else if (std::any_of(next.begin(), next.end(), [&](const auto& place) {
                                 if (place.file.empty())
                                     return false;
                                 auto* f = findCopy(place.file);
                                 return !f || !f->toy || f->lock.Busy() || !SeatAccepts(game->seats[target], *f) ||
                                        model.Incompatible(*f);
                             }))
                        Toast("A figure is unavailable.");
                    else if (SetWheel("giants", seatId, next))
                    {
                        if (!v.undoWheel)
                        {
                            v.priorWheel = current;
                            v.appliedWheel = next;
                            v.wheelOwner = owner;
                        }
                        else
                            v.wheelOwner.clear();
                        Toast(v.undoWheel ? "Previous wheel restored" : "Wheel updated. Hold View in Giants to swap.");
                    }
                    else
                        Toast("Wheel could not be saved.");
                    v.wheelConfirm = false;
                }
                return;
            }
            v.portraitSeat = (v.portraitSeat + dx + 4 * dy + 16) % 8;
            auto* star = members[v.portraitSeat];
            for (int i = 0; i < 8; i++)
            {
                float x = 21 + (i % 4) * 231, y = 95 + (i / 4) * 178;
                bool focus = i == v.portraitSeat;
                auto* f = members[i];
                c.box(x, y, 221, 169, IM_COL32(5, 20, 41, 185), 14, focus ? gold : edge, focus ? 3 : 1);
                c.portal(x + 110, y + 119, 102, ui::Col(ElementRgb(elements[i + 1])));
                if (f)
                {
                    int id = GiantsPortal::appearance(f->type, f->variant);
                    if (!focus || !IdlePreview(f->toy, f->variant, c.pt(x + 32, y - 18), 157 * c.s,
                                      figures::HatFor(f->stats, "giants"), GiantsPortal::loadout(f->stats)))
                    {
                        auto* art = HandheldArt(datadir::Text(artRoot / "poses" / (std::to_string(id) + ".png")), 224);
                        if (!art || !art->texture)
                            art = HandheldArt(BestPicturePath("giants", *f->toy, f->variant), 224);
                        c.art(art, x + 31, y + 1, 159, 124);
                    }
                }
                c.art(HandheldArt(ElementIconPath("giants", elements[i + 1]), 112), x + 8, y + 8, 35, 35);
                c.txt(x + 110, y + 146, 18, f ? f->DisplayName() : elementName(elements[i + 1]) + "   +",
                    focus ? gold : ink, .5f, 201);
                if (c.hit(x, y, 221, 169))
                    v.portraitSeat = i;
            }
            if (owner == v.wheelOwner && (c.action(26, 472, 179, "Y", "Undo wheel") || north))
            {
                v.undoWheel = true;
                v.wheelConfirm = true;
                v.comparedWheel = GetWheel("giants", seatId);
            }
            if (c.action(217, 472, 205, "-", "Check wheel") || key(ImGuiKey_GamepadBack))
            {
                v.undoWheel = false;
                v.wheelConfirm = true;
                v.comparedWheel = GetWheel("giants", seatId);
            }
            if (c.action(441, 472, 179, "X", "Next team") || west)
                v.squad = (v.squad + 1) % 3;
            if (c.action(638, 472, 295, "A", star ? "Find in lineup" : "Find this element", true) || accept)
            {
                v.portrait = false;
                changeOrder(0);
                v.selectedFile = star ? star->file : "";
                v.picking = true;
                if (!star)
                {
                    v.tab = 2;
                    v.element = v.portraitSeat + 1;
                    v.shelf = v.card = 0;
                    v.prefs[v.profile]["shelf"] = "0";
                }
            }
            return;
        }
        const int step = v.inspect ? 0
                                   : int(key(ImGuiKey_GamepadR2) || key(ImGuiKey_PageDown)) -
                                         int(key(ImGuiKey_GamepadL2) || key(ImGuiKey_PageUp));
        if (tab == 2 && step && !accessory)
        {
            v.element = (v.element + step + 9) % 9;
            v.card = 0;
            v.filters = false;
        }
        auto show = [&](int to) {
            if (to != 2 || tab != 1)
                v.picking = false;
            if (to == 1 && tab == 1)
                v.priorTab = 0;
            if (to == 0)
            {
                v.crewFromGuide = false;
                v.fromMuseum = false;
            }
            if (to != tab)
                v.priorTab = tab;
            v.tab = to;
            v.wheelConfirm = false;
            v.since = 0;
            v.held = false;
            v.filters = false;
            m_busyFrames = 3;
        };
        if (tab == 1 && v.picking)
        {
            v.row = std::clamp(v.row + dy, 0, int(team.size()));
            if (dx)
                v.row = std::clamp(v.row + dx * 4, 0, int(team.size()));
        }
        const bool filtering = tab == 2 && v.filters;
        if (filtering)
        {
            if (dx)
            {
                v.element = (v.element + dx + 9) % 9;
                v.card = 0;
            }
            if (dy > 0 || accept)
                v.filters = false;
        }
        auto fitsShelf = [&](const Figure* f) {
            if (tab != 2 || accessory)
                return true;
            switch (v.shelf)
            {
            case 3: return f->favourite;
            case 4: return !f->LastUsedIn("giants").empty();
            case 5: return HasProgress(*f) && f->level >= 15;
            case 6: return !HasProgress(*f) || (unsigned(f->stats.upgrades) & 0x3fcu) != 0x3fcu;
            case 7: return GiantsPortal::appearance(f->type, f->variant) != f->type || f->Kind() != VariantKind::Base;
            default: return true;
            }
        };
        auto includeToy = [&](const Toy* t) {
            if (tab != 2 || !v.shelf || accessory)
                return true;
            bool found = std::any_of(team.begin(), team.end(), [&](auto* f) { return f->toy == t && fitsShelf(f); });
            return v.shelf == 2 ? !found : found;
        };
        std::vector<const Toy*> list;
        for (auto* t : (accessory ? v.items : v.roster))
            if ((accessory || !v.element || t->element == elements[v.element]) && includeToy(t))
                list.push_back(t);
        int count = int(list.size());
        if (tab == 2 && !filtering && count)
        {
            if (dy < 0 && v.card < 4 && !accessory)
                v.filters = true;
            else
                v.card += dx + dy * 4;
            if (step && accessory)
                v.card = ((v.card / 8 + step + (count + 7) / 8) % ((count + 7) / 8)) * 8;
            v.card = std::clamp(v.card, 0, count - 1);
        }
        if (tab == 2 && v.lastCue != std::to_string(v.element))
        {
            if (!v.lastCue.empty() && v.element)
                PlayCue(nullptr);
            v.lastCue = std::to_string(v.element);
        }
        if (tab && v.tab == tab && target == v.seat)
        {
            std::string file =
                tab == 1 && v.picking && v.row < int(team.size()) ? team[v.row]->file : SettingGet(v.prefs, v.profile, "figure");
            auto stamp = fmt::format("{}:{}:{}:{}:{}:{}:{}", v.seat, v.element, v.order, v.squad, v.card, v.row, file);
            if (v.stamp != stamp)
            {
                auto& settings = v.prefs[v.profile];
                settings["seat"] = v.seat == 1 ? "2" : "0";
                settings["element"] = std::to_string(v.element);
                settings["card"] = std::to_string(v.card);
                settings["order"] = std::to_string(v.order);
                settings["team"] = std::to_string(v.squad);
                settings["row"] = std::to_string(v.row);
                settings["figure"] = file;
                v.saveAt = now + 300;
                v.stamp = stamp;
            }
        }
        if (v.saveAt && now >= v.saveAt)
        {
            if (!SaveHandheld())
                Toast("Could not remember selection");
            v.saveAt = 0;
        }
        const Figure* chosen = tab == 1 && v.picking ? (v.row < int(team.size()) ? team[v.row] : nullptr) : active;
        const Toy* toy = chosen ? chosen->toy : nullptr;
        auto copyBefore = [](const Figure* a, const Figure* b) {
            if (a->variant != b->variant)
                return a->variant < b->variant;
            if (a->file.size() != b->file.size())
                return a->file.size() < b->file.size();
            return a->file < b->file;
        };
        std::vector<const Figure*> copies;
        if (tab == 2)
        {
            v.card = std::clamp(v.card, 0, std::max(0, count - 1));
            toy = count ? list[v.card] : nullptr;
            for (auto* f : team)
                if (f->toy == toy && fitsShelf(f))
                    copies.push_back(f);
            // Seat, favorite and filter changes can reorder the lineup while the
            // card remains focused. Resolve the saved file, never its old offset.
            std::sort(copies.begin(), copies.end(), copyBefore);
            v.copyType = toy ? toy->type : -1;
            v.copy = 0;
            if (copies.size() > 1)
            {
                const auto pick = SettingGet(v.prefs, v.profile, "copy" + std::to_string(v.copyType));
                const auto match = std::find_if(copies.begin(), copies.end(),
                    [&](const Figure* f) { return f->file == pick; });
                const auto it = match == copies.end() ? std::find(copies.begin(), copies.end(), active) : match;
                if (it != copies.end())
                    v.copy = int(it - copies.begin());
            }
            chosen = copies.empty() ? nullptr : copies[v.copy];
        }

        if (tab == 1 && v.picking && chosen)
            for (auto* f : alternatives)
                if (GiantsCharacter(f->type) == GiantsCharacter(chosen->type))
                    copies.push_back(f);
        auto figureName = [](const Figure* f) { return f ? f->DisplayName() : std::string("Empty"); };
        auto copyLabel = [&](const Figure* f, bool separate = false) {
            int copies = 0, num = 1;
            for (const auto& member : model.figures)
                if (auto* other = &member; other->type == f->type && other->variant == f->variant)
                {
                    ++copies;
                    if (copyBefore(other, f))
                        ++num;
                }
            return copies > 1 ? fmt::format("{}Copy {}  #{}", separate ? "" : "  ·  ", num,
                                    f->serial.substr(f->serial.size() > 4 ? f->serial.size() - 4 : 0))
                              : std::string();
        };
        auto edit = [&]() {
            if (!chosen)
                return;
            cp.OpenFigure(chosen->path);
            if (cp.Writable(*chosen) && chosen->state != figures::AreaState::Damaged)
                cp.OpenEdit(*chosen);
            GoTo(Page::Collection);
        };
        auto favourite = [&]() {
            if (!chosen)
                return;
            const std::string file = chosen->file;
            if (SetFavourite(chosen->path, !chosen->favourite))
            {
                Toast(chosen->favourite ? "Removed from favorites" : "Added to favorites");
                v.selectedFile = file;
                cp.Reload();
            }
            else
                Toast("Could not update favorites");
        };
        auto place = [&]() {
            if (!chosen)
                return;
            if (OnlineSessionRunning() || m_online.launched)
            {
                Toast("Change figures in the game’s Toy Box");
                return;
            }
            if (!model.CanEditSeats())
            {
                Toast("Hold View in Giants for the quick-swap wheel");
                return;
            }
            if (occupied)
                return;
            if (chosen->lock.Busy() || chosen->realCopy || chosen->state == figures::AreaState::Damaged ||
                model.RealSeat(target) || model.Incompatible(*chosen))
            {
                Toast("Seat or figure unavailable. Check the Toy Box.");
                return;
            }
            const std::string path = chosen->path;
            cp.PutOn(target, path);
            if (model.seats.size() > size_t(target) && model.seats[target] == path)
            {
                PlayCue(toy, false, true);
                v.placedAt = now;
                v.previewType = -1;
                if (SettingInt(m_config, "odin", "vibration", 0) && !m_openPads.empty())
                    SDL_RumbleGamepad(m_openPads.front(), 22000, 33000, 115);
                v.row = 0;
                show(tab == 1 || v.priorTab == 1 ? 1 : 0);
            }
        };
        auto add = [&](bool quick = false) {
            if (!toy || OnlineSessionRunning() || m_online.launched)
            {
                GoTo(Page::Collection);
                return;
            }
            if (quick && occupied)
            {
                show(1);
                return;
            }
            cp.OpenAdd();
            cp.m_addSearch[0] = 0;
            cp.m_addLabel[0] = 0;
            cp.m_addToy = toy->type;
            cp.m_addJump = "##chosen";
            cp.m_addVersion = 0;
            if (quick && model.CanEditSeats() && !model.RealSeat(target) && game->seats[target].Takes(*toy))
            {
                bool finalCard = true;
                for (auto* card : v.roster)
                {
                    bool owned =
                        std::any_of(model.figures.begin(), model.figures.end(), [&](auto& f) { return f.toy == card; });
                    if ((card == toy) == owned)
                    {
                        finalCard = false;
                        break;
                    }
                }
                cp.CreateAddFigure(toy, toy->name);
                std::string made = cp.m_created;
                if (!made.empty())
                {
                    if (finalCard)
                        award("first_roster", "Every roster card collected   ·   Portal Master");
                    cp.CloseOverlay();
                    cp.PutOn(target, made);
                    if (model.seats.size() > size_t(target) && model.seats[target] == made)
                    {
                        PlayCue(toy, false, true);
                        v.placedAt = now;
                        v.row = 0;
                        show(v.priorTab == 1 ? 1 : 0);
                        return;
                    }
                }
            }
            GoTo(Page::Collection);
        };
        // Keep the small portraits cached, but cap full-body textures while browsing.
        if (tab == 2 || tab == 1)
        {
            const std::string prefix = "giants odin 900 ";
            auto it = m_cachedArt.lower_bound(prefix);
            int loaded = 0;
            for (; it != m_cachedArt.end() && it->first.starts_with(prefix); ++it)
                ++loaded;
            if (loaded >= 12)
            {
                m_pictures.Forget(ArtPictureKey + prefix);
                for (it = m_cachedArt.lower_bound(prefix); it != m_cachedArt.end() && it->first.starts_with(prefix);)
                {
                    it->second.Destroy();
                    it = m_cachedArt.erase(it);
                }
            }
        }
        auto picture = [&](const std::string& path, int w = 0) { return HandheldArt(path, w); };
        auto face = [&](const Toy* t, uint16_t variant = 0) {
            return t ? picture(PortraitPath("giants", *t, variant), 224) : nullptr;
        };
        Canvas c(m_boldFont, SettingInt(m_config, "odin", "large", 0), SettingInt(m_config, "odin", "contrast", 0));
        const auto cache = GameDataFolder("giants") / "launcher-cache";
        int scene = tab == 1 ? 200 : tab == 2 ? 202 : 205;
        const int scenes[] = { 205, 205, 209, 203, 202, 210, 200, 208, 201 };
        if (toy)
            for (int i = 1; i <= 8; i++)
                if (toy->element == elements[i])
                    scene = scenes[i];
        if (!tab)
        {
            RefreshProgress();
            // Prefer the last level over the menu. Imported saves can lack a
            // recorded visit, so use the next unfinished chapter in that case.
            int chapter = v.scene;
            if (!chapter && !v.ambiguous && !v.saveError && !v.noSaveFiles)
            {
                constexpr int order[] = {213,214,201,205,208,209,210,206,215,212,203,200,204,202,207,211};
                const auto& story = v.story[v.latestStory];
                if (story.readable && !story.empty) {
                    int index = 0;
                    while (index < 15 && (story.flags[index] & 1)) ++index;
                    chapter = order[index];
                }
            }
            if (SettingInt(m_config,"odin","chapter_art",1) && chapter >= 200 && chapter <= 215)
                scene = chapter;
        }
        auto* d = c.d;
        d->AddRectFilled({ 0, 0 }, c.screen, navy);
        auto background = [&](int id, int alpha) {
            auto* wall = picture(datadir::Text(cache / "scenes" / fmt::format("fullscreen_{:03}.png", id)));
            if (!wall) return false;
            const float shift = ui::Ctx().reduceMotion || v.safeMode ? 0.f : 10.f * std::sin(now * .00024f);
            d->AddImage(Ref(wall->texture), c.pt(-11 + shift, -6), c.pt(971 + shift, 546),
                wall->uv0,wall->uv1,IM_COL32(255,255,255,alpha));
            return true;
        };
        if (v.homeScene != scene) {
            v.oldScene = v.homeScene;
            v.homeScene = scene;
            v.sceneChanged = now;
        }
        bool fade = !v.safeMode && !ui::Ctx().reduceMotion && v.oldScene >= 0 && now - v.sceneChanged < 380;
        if (fade) background(v.oldScene, 255);
        if (!background(scene, fade ? int(255 * (now - v.sceneChanged) / 380) : 255) && !fade && scene != 205)
            background(205, 255);
        const auto dim = IM_COL32(5, 18, 43, 235);
        d->AddRectFilledMultiColor(c.pt(0, 0), c.pt(960, 540), dim, 0, 0, dim);
        d->AddRectFilledMultiColor(c.pt(0, 0), c.pt(960, 190), dim, dim, 0, 0);
        d->AddRectFilledMultiColor(c.pt(0, 310), c.pt(960, 480), 0, 0, dim, dim);
        if (tab == 2)
            c.box(0, 0, 960, 540, IM_COL32(5, 18, 43, 100));
        auto& avatar = v.preview;
        const int base = toy ? GiantsPortal::appearance(toy->type, chosen ? chosen->variant : 0) : -1;
        // Previews stay local to Inspection. The owned tree and the figure editor
        // always read the figure, including while a different path is on screen.
        if (!v.inspect || !v.details || !v.three)
            v.tryPath = 0;
        unsigned outfit = chosen ? GiantsPortal::loadout(chosen->stats) : 0;
        if (v.tryPath == 1 || v.tryPath == 2)
            outfit = AllUpgrades(v.upgrades, v.tryPath == 1 ? 1 : 3) & 0x3ffu;
        else if (v.tryPath == 3)
            outfit |= 1024;
        const bool performing = v.inspect && v.room == 1 && v.motion > 0;
        const int modelId = performing                                      ? base + 2000 * (1 + v.motion)
                            : v.inspect && v.room == 1 && v.comparison >= 0 ? v.comparison
                            : v.tryPath == 4                                ? base + 2000
                                                                            : base;
        bool mappedSkill = false;
        if (v.inspect && v.details && v.three && !v.tryPath && v.showSkill && v.skill >= 0 &&
            v.skill < int(v.upgrades.upgrades.size()))
        {
            const auto& skill = v.upgrades.upgrades[v.skill];
            const auto mask = 1u << skill.bit;
            unsigned previewBits = outfit;
            if (skill.path == UpgradePath::First || skill.path == UpgradePath::Second)
            {
                unsigned branch = skill.path == UpgradePath::First ? 1u : 3u;
                if ((previewBits & 3) != branch)
                    previewBits = (previewBits & ~451u) | branch;
            }
            // Only count a tier matching this purchase and the selected branch.
            if (avatar.type == base)
                for (auto& tier : avatar.tiers)
                {
                    if ((tier.mask & mask) && ((previewBits | mask) & tier.mask) == tier.value)
                    {
                        mappedSkill = true;
                        // A later tier in this group would otherwise hide this one.
                        for (auto& later : avatar.tiers)
                            if (later.group == tier.group && later.mask > tier.mask)
                                previewBits &= ~(later.mask & ~tier.mask & ~3u);
                    }
                }
            if (mappedSkill)
                outfit = previewBits | mask;
        }
        if (performing || v.comparison >= 0)
            outfit = 0;
        auto loadModel = [&]() { return LoadPreview(avatar, modelId); };
        auto preview = [&](float x, float top, float width, bool replay) {
            const bool ambient = tab != 2 && !v.inspect;
            if (v.previewType != modelId || v.previewTab != tab)
            {
                v.previewTab = tab;
                v.previewType = modelId;
                v.previewSince = now;
                v.readyReported = false;
                if (tab == 2 && !v.inspect)
                    v.pendingFocus = modelId;
                avatar.start = 0;
                if (!ambient)
                    StopCue();
            }
            if (!ambient && !replay && !v.inspect && now - v.previewSince < 75)
            {
                v.wake = v.previewSince + 75;
                return false;
            }
            if (!loadModel())
                return false;
            if (!v.previewTexture)
            {
                v.previewTexture = SDL_CreateTexture(
                    m_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, GiantsPortal::W, GiantsPortal::H);
                if (!v.previewTexture)
                    return false;
                SDL_SetTextureBlendMode(v.previewTexture, SDL_BLENDMODE_BLEND);
            }
            if (replay || !avatar.start)
            {
                avatar.yaw = v.inspect && !replay ? v.angle : -.32f;
                if ((replay || (v.inspect && !v.details && !v.room && !v.motion)) &&
                    !SettingInt(m_config, "odin", "quiet", 0))
                    PlayCue(toy);
                avatar.idleStart = ambient || (!replay && (v.details || v.room || ui::Ctx().reduceMotion));
                avatar.start = SDL_GetTicks();
                v.lastPreview = 0;
            }
            const float height = width * GiantsPortal::H / GiantsPortal::W;
            const auto a = c.pt(x - width / 2, top), b = c.pt(x + width / 2, top + height);
            const float oldYaw = avatar.yaw;
            // Home is a passive idle preview. Only the two browsing tabs handle rotation.
            if (tab == 1 || tab == 2)
            {
                auto& io = ImGui::GetIO();
                auto axis = [](ImGuiKey k) {
                    auto* state = ImGui::GetKeyData(k);
                    return state->Down ? state->AnalogValue : 0.f;
                };
                float turn = axis(ImGuiKey_GamepadRStickRight) - axis(ImGuiKey_GamepadRStickLeft);
                if (v.inspect && v.room != 2)
                    turn += int(ImGui::IsKeyDown(ImGuiKey_RightArrow) || ImGui::IsKeyDown(ImGuiKey_GamepadDpadRight)) -
                            int(ImGui::IsKeyDown(ImGuiKey_LeftArrow) || ImGui::IsKeyDown(ImGuiKey_GamepadDpadLeft));
                float dt = std::min(.05f, io.DeltaTime);
                avatar.yaw += turn * dt * 3.3f;
                auto origin = io.MouseClickedPos[0];
                if (ImGui::IsMouseDragging(0) && origin.x >= a.x && origin.x <= b.x && origin.y >= a.y &&
                    origin.y <= b.y)
                {
                    avatar.yaw += io.MouseDelta.x * .021f / c.s;
                }
            }
            if (v.inspect)
                v.angle = avatar.yaw;
            auto tick = SDL_GetTicks();
            float frame = float(tick - avatar.start) * .03f;
            if (avatar.idleStart)
                frame += avatar.spawn;
            if (performing)
            {
                frame = avatar.spawn + (tick - avatar.start) * .03f;
                if (v.motion == 2 && frame >= avatar.spawn + avatar.idle)
                {
                    v.motion = 0;
                    v.previewType = -1;
                    v.wake = tick + 16;
                    frame = avatar.spawn + avatar.idle - 1;
                }
            }
            else if (v.inspect && v.room == 1 && v.comparison >= 0)
                frame = float(avatar.spawn);
            const int shownHat = (performing || v.comparison >= 0) ? 0
                                 : v.inspect && v.room == 2        ? v.fitting
                                 : chosen                          ? figures::HatFor(chosen->stats, "giants")
                                                                   : 0;
            // Freeze the pose when switching the two paths. Use the union of
            // both equipped silhouettes so even a large weapon cannot zoom the view.
            if (v.inspect && v.details && v.tryPath != 4)
            {
                if (v.compareId != base || v.compareHat != shownHat)
                {
                    v.compareId = base;
                    v.compareHat = shownHat;
                    GiantsPortal::Bounds both;
                    for (unsigned bits :
                        { 0u, AllUpgrades(v.upgrades, 1) & 0x3ffu, AllUpgrades(v.upgrades, 3) & 0x3ffu, 1024u, outfit })
                    {
                        avatar.equip(shownHat, bits);
                        both.radius = std::max(both.radius, avatar.restingBounds.radius);
                        both.top = std::max(both.top, avatar.restingBounds.top);
                        both.bottom = std::min(both.bottom, avatar.restingBounds.bottom);
                    }
                    float scale = std::min(avatar.scale, both.fit());
                    v.comparisonView = { scale,
                        std::clamp(GiantsPortal::H * .89f - scale * avatar.feet, 8.f + both.top * scale,
                            GiantsPortal::H - 8.f + both.bottom * scale) };
                    v.lastPreview = 0;
                }
                frame = float(avatar.spawn);
            }
            if (avatar.equip(shownHat, outfit))
                v.lastPreview = 0;
            // Advance on an absolute 60 Hz clock in Lineup. Basing each deadline on
            // the previous late frame can turn a single missed refresh into sustained judder.
            const bool turning = oldYaw != avatar.yaw;
            const bool animate = !ui::Ctx().reduceMotion || frame < avatar.spawn || !ambient;
            const bool battery = ambient && SettingInt(m_config, "odin", "battery", 0);
            const double interval = tab == 1  ? (battery ? 1000. / 30 : 1000. / 60)
                                    : ambient ? (battery ? 100. : 50.)
                                              : 32.;
            if (!v.lastPreview || ((animate || turning) && (tick >= v.nextPreview || (turning && !animate))))
            {
                auto original = avatar.views.back();
                if (v.inspect && v.details && v.tryPath != 4)
                {
                    auto& b = avatar.restingBounds;
                    auto view = v.comparisonView;
                    if (view.scale > 0 && view.scale <= b.fit() && view.center - b.top * view.scale >= 7 &&
                        view.center - b.bottom * view.scale <= GiantsPortal::H - 7)
                        avatar.views.back() = view;
                }
                avatar.render(frame);
                avatar.views.back() = original;
                if (!v.readyReported)
                {
                    v.readyReported = true;
                    if (tab == 2 && !v.inspect)
                        v.pendingRender = modelId;
                }
                SDL_UpdateTexture(v.previewTexture, nullptr, avatar.pixels.data(), GiantsPortal::W * 4);
                if (!v.lastPreview || tick >= v.nextPreview + interval || tab != 1)
                    v.nextPreview = tick;
                v.nextPreview += interval;
                v.lastPreview = tick;
            }
            if (!ui::Ctx().reduceMotion || frame < avatar.spawn || (v.inspect && performing))
                v.wake = uint64_t(std::ceil(v.nextPreview));
            if ((tab == 1 || tab == 2) && !v.inspect && !SettingInt(m_config, "odin", "battery", 0))
            {
                int next = -1;
                if (tab == 2 && v.card + 1 < count)
                    next = GiantsPortal::appearance(list[v.card + 1]->type, 0);
                else if (tab == 1 && v.picking && v.row + 1 < int(team.size()))
                    next = GiantsPortal::appearance(team[v.row + 1]->type, team[v.row + 1]->variant);
                if (v.loading.valid() && v.loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                    v.spare = v.loading.get();
                if (next >= 0 && next != avatar.type && next != v.spare.type && !v.loading.valid())
                {
                    auto path = datadir::Text(cache / "portal" / (std::to_string(next) + ".portal"));
                    v.loading = std::async(std::launch::async, [next, path] {
                        GiantsPortal a;
                        a.load(next, path);
                        return a;
                    });
                }
            }
            if (frame < avatar.spawn)
            {
                if (auto* glow = picture(datadir::Text(cache / "portal" / "glow.png"), 128))
                {
                    float t = frame / avatar.spawn;
                    Color tint = (ui::Col(ElementRgb(toy->element)) & 0xffffffu) | (Color(240 * (1 - t)) << 24);
                    d->AddImage(Ref(glow->texture), a, b, glow->uv0, glow->uv1, tint);
                    for (int i = 0; i < 12; i++)
                    {
                        float u = x + width * .37f * std::sin(i * 2.4f + t * 3);
                        float y = top + height * (.88f - t * (.45f + .1f * (i % 4)));
                        d->AddImage(
                            Ref(glow->texture), c.pt(u - 15, y - 15), c.pt(u + 15, y + 15), glow->uv0, glow->uv1, tint);
                    }
                }
            }
            const int opacity =
                ui::Ctx().reduceMotion ? 255 : int(std::min<uint64_t>(255, (tick - avatar.start) * 3 + 48));
            d->AddImage(Ref(v.previewTexture), a, b, { 0, 0 }, { 1, 1 }, IM_COL32(255, 255, 255, opacity));
            return true;
        };
        if (!toy || accessory || !(v.inspect ? v.three : !v.staticArt))
            v.previewType = -1;
        auto inspect = [&]() {
            if (!toy || accessory)
            {
                if (chosen)
                    edit();
                return;
            }
            v.inspect = true;
            v.room = v.motion = 0;
            v.comparison = -1;
            v.angle = -.32f;
            v.showSkill = true;
            v.fitting = chosen ? std::clamp(int(figures::HatFor(chosen->stats, "giants")), 0, 96) : 0;
            std::error_code motionError;
            for (int p = 0; p < 2; p++)
                v.performance[p] = std::filesystem::is_regular_file(
                    cache / "motions" / (std::to_string(base + 4000 + p * 2000) + ".motion"), motionError);
            v.three = !v.staticArt;
            v.details = false;
            v.skill = v.tryPath = 0;
            v.previewPaths = 0;
            std::error_code previewError;
            v.hasDemo =
                std::filesystem::is_regular_file(cache / "portal" / (std::to_string(base) + ".demo"), previewError);
            v.mesh.yaw = -.40f;
            v.upgrades = Upgrades(*toy, "giants", "en", chosen ? chosen->variant : 0);
            v.icons = UpgradePicturePaths(*toy, chosen ? chosen->variant : 0, v.upgrades);
        };
        if (v.requestHats && tab == 2)
        {
            v.requestHats = false;
            if (toy && !accessory)
            {
                inspect();
                v.museumHats = true;
                v.room = 2;
                v.three = true;
            }
        }
        if (v.inspect && (!tab || !toy || accessory))
            v.inspect = false;
        if (v.inspect)
        {
            bool animated = loadModel();
            if (!animated && !v.safeMode && !v.loading.valid())
                v.mesh.load(base, datadir::Text(cache / "models" / (std::to_string(base) + ".mesh")));
            const auto& table = v.upgrades;
            int bits = chosen ? EditorBits(table, chosen->stats) : 0;
            if (animated && avatar.type == base)
                v.previewPaths = avatar.previewOptions(AllUpgrades(table, 1), AllUpgrades(table, 3));
            int hat = chosen ? figures::HatFor(chosen->stats, "giants") : 0;
            bool available = !v.safeMode && (animated || v.loading.valid() || !v.mesh.points.empty());
            if (!available)
                v.three = false;
            auto closeRoom = [&] {
                v.room = v.motion = 0;
                v.comparison = -1;
                v.previewType = -1;
                v.three = !v.safeMode;
            };
            if (v.room == 4 && chosen)
            {
                if (c.action(32, 17, 142, "B", "Back")) { closeRoom(); return; }
                c.txt(480, 38, 23, "Skylander mastery", gold, .5f);
                if (c.action(751, 17, 175, "Start", "History") || key(ImGuiKey_GamepadStart)) {
                    v.room = 3;
                    return;
                }
                if (animated) preview(219, 81, 409, false);
                else c.art(picture(BestPicturePath("giants", *toy, chosen->variant),900),24,84,386,280);
                c.txt(222, 438, 24, figureName(chosen), gold, .5f, 390);
                c.txt(222, 471, 17, fmt::format("Level {}   ·   {} hero points", std::min(15,chosen->level),
                    chosen->stats.heroPoints), ink, .5f, 390);
                const auto section = v.profile + ".history." + journalKey(*chosen);
                unsigned marks = SettingInt(v.prefs, section, "quests", 0) & 511;
                auto& cursor = v.questCursor;
                if (dx || dy) cursor = (cursor + dx + 3 * dy + 9) % 9;
                c.box(431, 79, 499, 405, navy, 16, edge);
                c.txt(454,109,20,"Upgrades",ink);
                const int total = MostUpgrades(table);
                const int bought = BoughtCount(table,bits);
                c.txt(901,109,20,total ? fmt::format("{} / {}",bought,total) : "Unavailable",gold,1);
                c.box(454,132,448,7,edge,3);
                if (total > 0 && bought > 0) c.box(454,132,448.f*std::min(total,bought)/total,7,gold,3);
                c.txt(454,164,18,"Heroic challenges",soft);
                c.txt(901,164,18,fmt::format("{} complete",std::popcount(chosen->stats.heroicChallenges)),ice,1);
                c.txt(454,201,18,"Equipped hat",soft);
                if (hat) c.art(picture(datadir::Text(cache/"hat-models"/(std::to_string(hat)+".png")),112),574,178,50,45);
                c.txt(901,201,18,hat ? cat.HatName(hat) : "None",ink,1,268);
                c.box(454,228,448,1,edge);
                c.txt(454,252,19,"Quest checklist",gold);
                c.txt(901,252,18,fmt::format("{} / 9   ·   Manual",std::popcount(marks)),soft,1);
                for (int n=0;n<9;++n) {
                    float x=454+(n%3)*152,y=276+(n/3)*50;
                    bool marked=(marks & (1u<<n))!=0;
                    c.box(x,y,143,41,marked ? IM_COL32(11,84,90,255) : IM_COL32(22,48,77,255),9,
                          cursor==n ? gold : edge,cursor==n ? 2.5f : 1.f);
                    c.txt(x+71,y+21,17,fmt::format("{} {}",marked ? "Done" : "Quest",n+1),marked?ice:ink,.5f,132);
                    if (c.hit(x,y,143,41) || (accept && cursor==n)) {
                        cursor=n;
                        v.prefs[section]["quests"]=std::to_string(marks^(1u<<n));
                        if (!SaveHandheld()) Toast("Quest mark could not be saved.");
                        return;
                    }
                }
                c.txt(678,452,16,"A   Mark quest     ·     Stored with this profile",soft,.5f,450);
                return;
            }
            if (v.room == 3 && chosen)
            {
                if (c.action(188, 16, 150, "B", "Back"))
                {
                    closeRoom();
                    return;
                }
                c.txt(365, 38, 24, "Figure history", gold);
                if (c.action(733,16,187,"Start","Mastery") || key(ImGuiKey_GamepadStart)) {
                    v.room=4;
                    return;
                }
                if (animated)
                    preview(222, 80, 417, false);
                else
                    c.art(picture(BestPicturePath("giants", *toy, chosen->variant), 900), 24, 88, 396, 279);
                c.txt(233, 460, 23, figureName(chosen), gold, .5f, 406);
                c.box(462, 90, 461, 383, navy, 16, edge);
                auto section = v.profile + ".history." + journalKey(*chosen);
                auto first = SettingGet(v.prefs, section, "first", "");
                auto latest = SettingGet(v.prefs, section, "latest", "");
                std::string teams;
                for (int n = 0; n < 3; n++)
                {
                    auto id = v.profile + ".p1." + std::to_string(n);
                    if (SettingGet(v.prefs, id, teamKey(toy)) == chosen->file)
                        teams += (teams.empty() ? "" : "   ·   ") +
                                 SettingGet(v.prefs, id, "name", fmt::format("Team {}", n + 1));
                }
                auto row = [&](int i, std::string label, std::string value) {
                    c.txt(489, 124 + i * 68, 16, label, soft);
                    c.txt(489, 151 + i * 68, 20, value, ink, 0, 416);
                };
                row(0, "First recorded here", first.empty() ? "No recorded session yet" : first);
                auto last = chosen->LastUsedIn("giants");
                row(1, "Last used in Giants", last.empty() ? "No usage recorded" : last.substr(0, 10));
                row(2, "Team memberships", teams.empty() ? "No team yet" : teams);
                row(3, "Latest milestone", latest.empty() ? "No new milestone recorded" : latest);
                row(4, "Saved progress",
                    fmt::format("Lv {}   ·   {} upgrades   ·   {} challenges", std::min(15, chosen->level),
                        BoughtCount(table, bits), std::popcount(chosen->stats.heroicChallenges)));
                return;
            }
            if (v.room == 1)
            {
                if (c.action(190, 16, 126, "B", "Back"))
                {
                    closeRoom();
                    return;
                }
                c.txt(335, 37, 22, "Showcase", gold, 0, 214);
                if (c.action(578, 16, 146, "R3", "Replay") || key(ImGuiKey_GamepadR3))
                {
                    v.previewType = -1;
                    v.comparison = -1;
                    if (!v.motion)
                        v.room = 3;
                }
                if (c.action(737, 16, 189, "-", "Voice") || key(ImGuiKey_GamepadBack))
                    PlayCue(toy);
                c.portal(474, 424, 255, ui::Col(ElementRgb(toy->element)));
                if (animated)
                    preview(474, 62, 487, v.room == 3);
                else if (!v.loading.valid())
                    c.txt(480, 230, 21, "This model is unavailable", ink, .5f);
                if (v.room == 3)
                    v.room = 1;
                // Select the regular and all matching alternate files without changing the tag.
                int original = toy->type;
                if (original == 28)
                    original = 16;
                if (original == 404 || original == 416 || original == 419 || original == 430)
                    original -= 400;
                std::vector<std::pair<int, std::string>> alts;
                auto* origin = cat.Find(original);
                if (origin)
                {
                    alts.emplace_back(original, origin->name);
                    for (auto& variant : origin->variants)
                    {
                        auto id = GiantsPortal::appearance(original, variant.id);
                        if (id != original &&
                            std::none_of(alts.begin(), alts.end(), [&](auto& a) { return a.first == id; }))
                            alts.emplace_back(id, variant.name);
                    }
                    for (int id : { 28, 404, 416, 419, 430 })
                        if ((id == 28 ? 16 : id - 400) == original)
                            if (auto* ref = cat.Find(id))
                                alts.emplace_back(id, ref->name);
                }
                auto select = [&](int p) {
                    v.motion = p;
                    v.comparison = -1;
                    v.previewType = -1;
                };
                c.box(0, 442, 960, 98, navy);
                std::string name = chosen ? figureName(chosen) : toy->name;
                for (auto& a : alts)
                    if (v.comparison == a.first)
                        name = a.second;
                c.txt(480, 463, 18,
                    name + (performing             ? "   ·   Original gear"
                               : v.comparison >= 0 ? "   ·   Edition study"
                                                   : "   ·   RS to turn"),
                    ink, .5f, 845);
                if (c.action(25, 485, 157, "A", "Idle", !performing && v.comparison < 0) || accept)
                    select(0);
                if (v.performance[0] && (c.action(193, 485, 183, "X", "Movement", v.motion == 1) || west))
                    select(1);
                if (v.performance[1] && (c.action(386, 485, 194, "Y", "Celebrate", v.motion == 2) || north))
                    select(2);
                if (alts.size() > 1 &&
                    (c.action(590, 485, 211, "RT", "Editions", v.comparison >= 0) || key(ImGuiKey_GamepadR2)))
                {
                    auto it = std::find_if(alts.begin(), alts.end(), [&](auto& a) { return a.first == v.comparison; });
                    v.motion = 0;
                    v.comparison = it == alts.end() || ++it == alts.end() ? alts.front().first : it->first;
                    v.previewType = -1;
                }
                if (c.action(812, 485, 122, "LT", "Film") || key(ImGuiKey_GamepadL2))
                    movie(origin ? origin : toy);
                return;
            }
            if (v.room == 2)
            {
                if (c.action(188, 16, 150, "B", "Cancel"))
                {
                    Back();
                    return;
                }
                c.txt(365, 37, 23, "Hat collection", gold);
                c.txt(929, 37, 17, "Try on   ·   Preview only", ice, 1);
                v.fitting = std::clamp(v.fitting + inspectAcross + 4 * inspectMove, 0, 96);
                const int page = std::max(0, v.fitting - 1) / 12;
                c.portal(233, 380, 194, ui::Col(ElementRgb(toy->element)));
                if (animated)
                    preview(233, 73, 417, false);
                else if (!v.loading.valid())
                    c.txt(232, 228, 18, "3D unavailable", soft, .5f);
                c.box(30, 410, 402, 46, navy, 12, edge);
                c.txt(231, 433, 21, v.fitting ? cat.HatName(v.fitting) : "No hat", gold, .5f, 382);
                c.box(452, 86, 480, 371, navy, 15, edge);
                if (c.action(467, 99, 122, "LT", "Prev") || key(ImGuiKey_GamepadL2))
                    v.fitting = ((page + 7) % 8) * 12 + 1;
                if (c.action(795, 99, 122, "RT", "Next") || key(ImGuiKey_GamepadR2))
                    v.fitting = ((page + 1) % 8) * 12 + 1;
                c.txt(693, 121, 19, fmt::format("{} / 8", page + 1), ink, .5f);
                for (int n = 0; n < 12; n++)
                {
                    int id = 1 + 12 * page + n;
                    float x = 470 + (n % 4) * 113, y = 153 + (n / 4) * 99;
                    c.box(x, y, 104, 91, IM_COL32(20, 50, 84, 245), 10, id == v.fitting ? gold : edge,
                        id == v.fitting ? 3 : 1);
                    auto icon = picture(datadir::Text(cache / "hat-models" / (std::to_string(id) + ".png")), 112);
                    if (icon)
                        c.art(icon, x + 5, y + 4, 94, 81);
                    else
                        c.txt(x + 52, y + 42, 16, cat.HatName(id), ink, .5f, 96);
                    if (c.hit(x, y, 104, 91))
                        v.fitting = id;
                }
                if (c.action(30, 475, 194, "X", "Remove") || west)
                    v.fitting = 0;
                if (c.action(236, 475, 195, "Y", "Reset") || north)
                    v.fitting = std::clamp(hat, 0, 96);
                if (chosen && !chosen->realCopy && cp.Writable(*chosen) &&
                    chosen->state != figures::AreaState::Damaged && m_session.Running().empty())
                {
                    if (c.action(454, 475, 477, "A", "Review in editor", true) || accept)
                    {
                        closeRoom();
                        v.museumHats = false;
                        v.inspect = false;
                        edit();
                        if (cp.m_editing)
                            figures::SetHatFor(cp.m_edit, "giants", v.fitting);
                    }
                }
                else
                    c.txt(698, 496, 17, "Preview only   ·   No writable figure", soft, .5f);
                return;
            }
            if (c.action(188, 17, 108, "B", "Back"))
            {
                if (v.details)
                    v.details = false;
                else
                    v.inspect = false;
                return;
            }
            if (c.action(308, 17, 216, "L3", "Showcase") || key(ImGuiKey_GamepadL3))
            {
                v.room = 1;
                v.three = true;
                v.details = false;
                v.motion = 0;
                v.previewType = -1;
                return;
            }
            if (c.action(536, 17, 176, "X", v.details ? "Overview" : "Skill tree") || west)
                v.details = !v.details;
            if (available && (c.action(724, 17, 206, "Y", v.three ? "Original art" : "3D model", v.three) || north))
                v.three = !v.three;
            c.box(0, 73, 960, 1, edge);
            c.portal(231, 380, 182, ui::Col(ElementRgb(toy->element)));
            if (v.three && animated)
            {
                if (!preview(231, 68, 427, key(ImGuiKey_GamepadR3)))
                    v.three = false;
                c.txt(231, 415, 16, "Rotate left / right   ·   R3  Replay", ice, .5f, 396);
            }
            else if (v.three && !v.loading.valid())
            {
                auto& io = ImGui::GetIO();
                if (ImGui::IsMouseDragging(0) && io.MousePos.x < c.pt(447, 0).x)
                {
                    v.mesh.yaw += io.MouseDelta.x * .012f / c.s;
                }
                float turn = int(ImGui::IsKeyDown(ImGuiKey_RightArrow) || ImGui::IsKeyDown(ImGuiKey_GamepadDpadRight) ||
                                 ImGui::IsKeyDown(ImGuiKey_GamepadRStickRight)) -
                             int(ImGui::IsKeyDown(ImGuiKey_LeftArrow) || ImGui::IsKeyDown(ImGuiKey_GamepadDpadLeft) ||
                                 ImGui::IsKeyDown(ImGuiKey_GamepadRStickLeft));
                if (turn)
                {
                    v.mesh.yaw += turn * std::min(.05f, io.DeltaTime) * 2.7f;
                    m_busyFrames = 3;
                }
                if (auto* tex = v.mesh.draw(m_renderer))
                    d->AddImage(Ref(tex), c.pt(20, 78), c.pt(442, 430));
                c.txt(231, 415, 15, "Base mesh   ·   Drag or use left / right", ice, .5f, 394);
            }
            else
                c.art(picture(BestPicturePath("giants", *toy, chosen ? chosen->variant : 0), 1000), 25, 86, 408, 306);
            c.box(25, 436, 412, 83, navy, 14, edge);
            c.art(picture(ElementIconPath("giants", toy->element)), 42, 455, 45, 45);
            c.txt(104, 463, 26, chosen ? figureName(chosen) : toy->name, ink, 0, 319);
            if (v.tryPath && v.three && v.details)
                c.txt(104, 496, 17,
                    v.tryPath == 4   ? "Animation preview"
                    : v.tryPath == 3 ? "Series 2   ·   Wow Pow preview"
                    : v.tryPath == 1 ? "Path A   ·   Preview only"
                                     : "Path B   ·   Preview only",
                    gold);
            else if (v.details && v.three)
                c.txt(104, 496, 16,
                    mappedSkill   ? "Skill preview   ·   Unsaved"
                    : v.showSkill ? "No separate gear change"
                                  : "Equipped look",
                    ice, 0, 306);
            else
                c.txt(104, 496, 17,
                    elementName(toy->element) +
                        (chosen && !copyLabel(chosen).empty() ? copyLabel(chosen)
                         : toy->category == Category::Giant ? "   ·   Giant" : "   ·   Skylander"),
                    ice, 0, 319);
            c.box(458, 90, 472, 359, navy, 16, edge);
            if (v.details && !table.upgrades.empty())
            {
                const int n = int(table.upgrades.size());
                if (inspectMove)
                {
                    v.tryPath = 0;
                    v.showSkill = true;
                }
                v.skill = (v.skill + inspectMove + n) % n;
                const int path = ChosenPath(bits);
                c.txt(480, 116, 20, "Upgrade tree", gold);
                c.txt(
                    910, 116, 16, fmt::format("{} / {} owned", BoughtCount(table, bits), MostUpgrades(table)), ice, 1);
                const char* labels[] = { "Basic", "Path A", "Path B", "Soul Gem", "Wow Pow" };
                int counts[5]{};
                for (int i = 0; i < n; i++)
                {
                    auto& ability = table.upgrades[i];
                    int group = std::clamp(int(ability.path), 0, 4);
                    int col = counts[group]++;
                    float x = 589 + col * 60, y = 141 + group * 50;
                    if (group == 4)
                    {
                        x = 855;
                        y = 291;
                    }
                    if (!col)
                        c.txt(group == 4 ? 839 : 477, y + 21, 16, labels[group], group == path && path ? gold : soft,
                            group == 4 ? 1 : 0, 95);
                    const bool bought = chosen && UpgradeBought(table, bits, ability);
                    const bool locked = (group == 1 || group == 2) && path && path != group;
                    if (col)
                        d->AddLine(c.pt(x - 16, y + 21), c.pt(x, y + 21), bought ? gold : edge, 3 * c.s);
                    if (group == 1 || group == 2)
                    {
                        float a = group == 1 ? 884 : 904;
                        if (col == 0)
                        {
                            auto line = group == path ? gold : edge;
                            d->AddLine(c.pt(814, 162), c.pt(a, 162), line, 2 * c.s);
                            d->AddLine(c.pt(a, 162), c.pt(a, y + 21), line, 2 * c.s);
                            d->AddLine(c.pt(755, y + 21), c.pt(a, y + 21), line, 2 * c.s);
                            c.txt(a - 9, y + 10, 13,
                                locked          ? "Locked"
                                : group == path ? "Chosen"
                                                : "",
                                locked ? soft : gold, 1);
                        }
                    }
                    c.box(x, y, 46, 42, bought ? IM_COL32(18, 103, 118, 255) : navy, 8,
                        i == v.skill ? gold
                        : bought     ? ice
                                     : edge,
                        i == v.skill ? 3 : 1);
                    auto* icon = i < int(v.icons.size()) ? picture(v.icons[i], 112) : nullptr;
                    if (icon)
                        c.art(icon, x + 4, y + 3, 38, 36);
                    else
                        c.txt(x + 23, y + 21, 16, std::to_string(i + 1), ink, .5f);
                    if (bought)
                        d->AddCircleFilled(c.pt(x + 43, y + 3), 5 * c.s, ice);
                    if (locked)
                        c.box(x + 3, y + 3, 40, 36, IM_COL32(4, 15, 39, 139), 6);
                    if (c.hit(x, y, 46, 42))
                    {
                        v.skill = i;
                        v.tryPath = 0;
                        v.showSkill = true;
                    }
                }
                const auto& skill = table.upgrades[v.skill];
                auto pathName = skill.path == UpgradePath::First    ? table.pathNames[0]
                                : skill.path == UpgradePath::Second ? table.pathNames[1]
                                                                    : std::string();
                c.txt(480, 353, 17, UpgradeName(skill.name, "en"), ink, 0, 300);
                c.txt(909, 353, 16, UpgradeBought(table, bits, skill) ? "Owned" : fmt::format("{} gold", skill.price),
                    gold, 1, 112);
                if (!pathName.empty())
                    c.txt(480, 374, 15, pathName, ice, 0, 416);
                auto line = UpgradeLine(skill.description, "en");
                d->PushClipRect(c.pt(476, 372), c.pt(918, 445), true);
                d->AddText(
                    c.font, 18 * c.s, c.pt(481, pathName.empty() ? 370 : 386), ink, line.c_str(), nullptr, 426 * c.s);
                d->PopClipRect();
            }
            else
            {
                c.txt(482, 123, 22, "Figure progress", gold);
                if (chosen && (c.action(648, 96, 165, "Start", "Mastery") || key(ImGuiKey_GamepadStart)))
                {
                    v.room = 4;
                    return;
                }
                c.txt(905, 123, 17, chosen ? chosen == active ? "Equipped" : "Owned" : "Unowned", ice, 1);
                const bool valid = chosen && HasProgress(*chosen);
                auto fact = [&](int i, const char* label, std::string value) {
                    float y = 159 + i * 35;
                    c.txt(483, y, 17, label, soft);
                    c.txt(905, y, 18, valid ? value : "—", ink, 1, 220);
                };
                if (valid)
                {
                    auto& st = chosen->stats;
                    fact(0, "Level", fmt::format("{} / 15", std::min(15, chosen->level)));
                    fact(1, "Experience", std::to_string(figures::TotalExperience(st)));
                    fact(2, "Gold", std::to_string(st.gold));
                    fact(3, "Hat", hat ? cat.HatName(hat) : "None");
                    if (hat)
                        c.art(picture(datadir::Text(cache / "hat-models" / (std::to_string(hat) + ".png"))), 538, 247,
                            38, 34);
                    fact(4, "Upgrades", fmt::format("{} / {}", BoughtCount(table, bits), MostUpgrades(table)));
                    fact(5, "Heroic challenges", std::to_string(std::popcount(st.heroicChallenges)));
                    fact(6, "Hero points", std::to_string(st.heroPoints));
                    fact(7, "Playtime", fmt::format("{}h {:02}m", st.playSeconds / 3600, (st.playSeconds / 60) % 60));
                }
                else
                    c.txt(694, 251, 20, "No saved progress on this figure", soft, .5f, 410);
            }
            const bool canTry = v.details && v.three && (v.previewPaths || v.hasDemo);
            if ((!canTry && c.action(458, 475, 151, "-", "Voice")) || key(ImGuiKey_GamepadBack))
                PlayCue(toy);
            if (v.details)
            {
                if (canTry)
                {
                    const int next = v.tryPath < 1 && (v.previewPaths & 1)   ? 1
                                     : v.tryPath < 2 && (v.previewPaths & 2) ? 2
                                     : v.tryPath < 3 && (v.previewPaths & 4) ? 3
                                     : v.tryPath < 4 && v.hasDemo            ? 4
                                                                             : 0;
                    const char* options[] = { chosen ? "Equipped" : "Original", "Try A", "Try B", "Wow Pow",
                        "Animation" };
                    if (c.action(458, 475, 151, "A", options[next], true) || accept)
                    {
                        v.tryPath = next;
                        v.showSkill = false;
                    }
                }
                if (c.action(620, 475, 144, "↑", "Previous"))
                {
                    v.skill = (v.skill + int(table.upgrades.size()) - 1) % std::max(1, int(table.upgrades.size()));
                    v.tryPath = 0;
                    v.showSkill = true;
                }
                if (c.action(776, 475, 154, "↓", "Next"))
                {
                    v.skill = (v.skill + 1) % std::max(1, int(table.upgrades.size()));
                    v.tryPath = 0;
                    v.showSkill = true;
                }
            }
            else if (c.action(620, 475, 140, "RT", "Hats") || key(ImGuiKey_GamepadR2))
            {
                v.room = 2;
                v.three = true;
                v.fitting = std::clamp(hat, 0, 96);
                v.previewType = -1;
            }
            else if (chosen && (c.action(771, 475, 159, "A", "Edit", true) || accept))
            {
                v.inspect = false;
                edit();
            }
            return;
        }
        if (!tab && v.clean)
        {
            if (toy && (v.staticArt || !preview(480, 12, 656, false)))
                c.art(picture(BestPicturePath("giants", *toy, chosen ? chosen->variant : 0), 900), 160, 35, 640, 470);
            if (c.hit(0, 0, 960, 540) || accept || west || north || key(ImGuiKey_GamepadR2))
                v.clean = false;
            return;
        }
        if (c.action(15, 10, 141, tab ? "…" : "LT", "Guide") || (!tab && key(ImGuiKey_GamepadL2)) || key(ImGuiKey_G))
        {
            v.panel = 1;
            v.museumCard = v.filter = v.ownership = 0;
            v.search.clear();
            v.searching = false;
            constexpr int order[] = { 213, 214, 201, 205, 208, 209, 210, 206, 215, 212, 203, 200, 204, 202, 207, 211 };
            v.chapterCard = 0;
            for (int i = 0; i < 16; i++)
                if (v.scene == order[i])
                    v.chapterCard = i;
            return;
        }
        if (dialogLogo)
            c.art(dialogLogo, 169, 6, 94, 49);
        c.box(35, 61, 890, 1, edge);
        c.txt(280, 31, 16, "LB", soft, .5f);
        c.txt(668, 31, 16, "RB", soft, .5f);
        const char* tabs[] = { "Home", "Lineup", "Collection" };
        for (int i = 0; i < 3; i++)
        {
            float x = 357 + i * 112;
            c.txt(x, 31, 19, tabs[i], i == tab ? ink : soft, .5f);
            if (i == tab)
                c.box(x - 32, 59, 64, 3, gold, 1);
            if (c.hit(x - 54, 5, 108, 55))
                show(i);
        }
        c.txt(771, 31, 17, ProfileName(m_profiles.Active()), ink, .5f, 115);
        if (c.hit(709, 6, 120, 48))
            m_profilesOpen = true;
        c.box(834, 10, 103, 42, navy, 9, edge);
        c.txt(886, 31, 17, "Settings", ink, .5f);
        const bool teamShortcut = tab == 1 && !accessory && !v.inspect;
        if (c.hit(834, 6, 103, 48) || (!teamShortcut && tab != 2 && key(ImGuiKey_GamepadStart)))
        {
            GoTo(Page::GameSettings);
            return;
        }
        const bool sticks = SettingInt(m_config, "odin", "sticks", 0);
        if (!tab && key(sticks ? ImGuiKey_GamepadR3 : ImGuiKey_GamepadL3))
            GoTo(Page::Settings);
        if (!tab && key(sticks ? ImGuiKey_GamepadL3 : ImGuiKey_GamepadR3))
            m_profilesOpen = true;
        float foot = tab ? 467 : 454;
        c.box(0, foot, 960, 540 - foot, navy);
        c.box(35, foot, 890, 1, edge);
        auto tag = [&](const Figure* f, float x, const char* label, float max) {
            float y = (foot + 540) / 2;
            if (f)
                c.art(face(f->toy, f->variant), x, y - 24, 48, 48);
            else
            {
                c.box(x + 3, y - 21, 42, 42, navy, 21, edge, 1.5f);
                c.txt(x + 24, y, 26, "+", soft, .5f);
            }
            c.txt(x + 58, y - 13, 15, label, ice);
            c.txt(x + 58, y + 11, 19, figureName(f), ink, 0, max);
            return c.hit(x, foot + 4, max + 60, 540 - foot - 8);
        };
        if (toy)
        {
            float x = tab == 0 ? 690 : tab == 1 ? 700 : 765;
            float h = tab == 0 ? 322 : tab == 1 ? 247 : 243;
            float w = tab == 0 ? 458 : tab == 1 ? 400 : 349;
            float y = tab == 0 ? 70 : tab == 1 ? 79 : 82;
            if (auto* glow = picture(datadir::Text(cache / "portal/glow.png"), 128))
            {
                float pulse = ui::Ctx().reduceMotion ? 0.f : std::sin(now * .002f);
                if (!tab && v.placedAt && now - v.placedAt < 650 && !ui::Ctx().reduceMotion)
                    pulse += 5.f * (1.f - (now - v.placedAt) / 650.f);
                auto tint = (ui::Col(ElementRgb(toy->element)) & 0xffffffu) | (Color(110 + 18 * pulse) << 24);
                d->AddImage(Ref(glow->texture), c.pt(x - w * .59f, y - 32), c.pt(x + w * .59f, y + h + 15), glow->uv0,
                    glow->uv1, tint);
            }
            c.portal(x, y + h - 18, w * .44f, ui::Col(ElementRgb(toy->element)));
            if (!tab && v.placedAt && now - v.placedAt < 1100 && !ui::Ctx().reduceMotion && !v.safeMode)
            {
                // Use the element emblem and glow extracted from this disc.
                float t = float(now-v.placedAt)/1100.f;
                int alpha = int(235 * std::sin(3.141593f*t));
                auto* seal = picture(ElementIconPath("giants",toy->element));
                for (int i=0;i<6;++i) {
                    float a = i*1.047198f + t*2.2f;
                    float radius = 94+74*t;
                    float u = x + radius*std::cos(a), z = y+h-38-186*t+42*std::sin(a);
                    float side = 25.f + 12.f*std::sin(a+t);
                    c.art(seal,u-side/2,z-side/2,side,side,IM_COL32(255,255,255,alpha));
                }
                m_busyFrames=3;
            }
            bool rendered = tab != 2 && !accessory && !v.staticArt &&
                            preview(x, tab == 0 ? 64.f : 70.f, tab == 0 ? 448.f : 345.f, false);
            if (tab == 2 && !accessory)
            {
                auto chip = [&](float left, float wide, const std::string& label) {
                    c.box(left, 72, wide, 32, navy, 9, edge);
                    c.txt(left + wide / 2, 88, 16, label, ice, .5f, wide - 8);
                    return c.hit(left, 72, wide, 32);
                };
                if (copies.size() > 1)
                {
                    if (chip(597, 95, "L3  Next copy") ||
                        key(ImGuiKey_GamepadL3))
                    {
                        v.copy = (v.copy + 1) % copies.size();
                        v.prefs[v.profile]["copy" + std::to_string(toy->type)] = copies[v.copy]->file;
                        v.saveAt = now + 100;
                        v.previewType = -1;
                        return;
                    }
                }
                else if (v.safeMode)
                    chip(597, 95, "Recovery");
                else if (chip(597, 95, v.staticArt ? "L3   3D" : "L3   Art") || key(ImGuiKey_GamepadL3))
                {
                    v.staticArt = !v.staticArt;
                    v.previewType = -1;
                    StopCue();
                }
                if (!v.staticArt)
                {
                    bool replay = chip(827, 107, "R3   Replay") || key(ImGuiKey_GamepadR3);
                    rendered = preview(x, 101, 296, replay);
                    c.txt(x - 5, 88, 16,
                        rendered                                      ? "RS   Rotate"
                        : avatar.type == base && avatar.parts.empty() ? "Art only"
                                                                      : "",
                        ink, .5f, 124);
                }
            }
            if (!rendered)
                c.art(picture(BestPicturePath("giants", *toy, chosen ? chosen->variant : 0), 900), x - w / 2,
                    y + (tab == 2 ? 23 : 0), w, h - (tab == 2 ? 23 : 0));
            if (tab)
            {
                c.box(x - 169, 332, 338, 73, IM_COL32(3, 18, 40, 198), 12);
                c.txt(x, 353, 29, chosen ? figureName(chosen) : toy->name, ink, .5f, 321);
                std::string detail = toy->element == Element::None ? "Accessory" : elementName(toy->element);
                if (toy->category == Category::Giant)
                    detail += "  ·  Giant";
                if (chosen)
                    detail += copyLabel(chosen);
                c.txt(x + 12, 388, 17, detail, ink, .5f, 318);
                c.art(picture(ElementIconPath("giants", toy->element)),
                    x - 14 - c.font->CalcTextSizeA(21.76f * c.s, FLT_MAX, 0, detail.c_str()).x / (2 * c.s), 377, 22,
                    22);
                std::string stats = chosen ? "On the portal" :
                    occupied ? "Clear " + slotName + " in Lineup first" : "Hold A to create & equip";
                if (chosen && HasProgress(*chosen))
                {
                    stats = fmt::format("Lv {}   ·   {} gold   ·   {} upgrades", std::min(chosen->level, 15),
                        chosen->stats.gold, std::popcount(unsigned(chosen->stats.upgrades) & 0x3fcu));
                }
                else if (chosen)
                    stats = chosen == active ? "On the portal" : "Ready to equip";
                if (occupied && chosen != active && tab == 1)
                    stats = "Clear " + slotName + " in Lineup to add another";
                c.box(x - 168, 410, 336, 39, navy, 10, edge);
                c.txt(x, 429, 17, stats, ice, .5f, 321);
            }
        }
        if (!tab)
        {
#ifdef __ANDROID__
            if (now >= v.batteryAt)
            {
                v.batteryAt = now + 30000;
                auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
                auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
                if (env && activity)
                {
                    auto cls = env->GetObjectClass(activity);
                    auto method = env->GetMethodID(cls, "powerLabel", "()Ljava/lang/String;");
                    if (method)
                    {
                        auto label = static_cast<jstring>(env->CallObjectMethod(activity, method));
                        if (label && !env->ExceptionCheck())
                        {
                            if (auto* chars = env->GetStringUTFChars(label, nullptr))
                            {
                                v.power = chars;
                                env->ReleaseStringUTFChars(label, chars);
                            }
                            env->DeleteLocalRef(label);
                        }
                    }
                    if (env->ExceptionCheck())
                        env->ExceptionClear();
                    env->DeleteLocalRef(cls);
                    env->DeleteLocalRef(activity);
                }
            }
#endif
            c.txt(921, 85, 16, v.power, ink, 1, 173);
            // The celebration replaces the Clean view control, including its hit target.
            const bool recapVisible = v.recapUntil > now && !v.recap.empty();
            if (toy && !recapVisible)
            {
                c.txt(456, 85, 16, "RT   Clean view", ice, 0, 127);
                if (c.hit(429, 65, 146, 45) || key(ImGuiKey_GamepadR2))
                    v.clean = true;
            }
            if (auto* logo = picture(datadir::Text(cache / "logo.png")))
                c.art(logo, 54, 85, 340, 178);
            else
                c.txt(222, 211, 40, "Skylanders Giants", ink, .5f, 375);
            const bool running = !m_session.Running().empty();
            const auto state = SlotStatus(m_s);
            const bool ready = state.state == SlotState::Ready || state.state == SlotState::UpdateAvailable;
            const bool choose = state.state == SlotState::NoDisc || state.state == SlotState::DiscGone;
            const bool install = state.state == SlotState::ReadyToInstall;
            if (c.action(71, 332, 158, "A", running ? "Resume" : ready ? "Play" : choose ? "Select ISO"
                    : install ? "Install" : "Game hub", true) || accept)
            {
                StopCue();
                if (running)
                {
                    if (!m_session.Show())
                        Toast("Return to Giants from Android Recents.");
                }
                else if (choose)
                {
                    GoTo(Page::Play);
                    Browse();
                }
                else if (install)
                {
                    GoTo(Page::Play);
                    StartInstall();
                }
                else if (!ready)
                    GoTo(Page::Play);
                else
                    PlayNow();
            }
            const bool flipped = SettingInt(m_config, "odin", "flip", 0);
            if (c.action(240, 332, 134, flipped ? "Y" : "X", "Lineup") || (flipped ? north : west))
                show(1);
            const float fraction = m_progress.rows.empty() ? 0.f : float(m_progress.unlocked) / m_progress.rows.size();
            const auto progress = fmt::format(
                "{} / {} achievements   ·   {}%", m_progress.unlocked, m_progress.rows.size(), int(fraction * 100));
            c.txt(225, 283, 21, v.chapter.empty() ? ProfileName(m_profiles.Active()) : v.chapter, ink, .5f, 408);
            const auto& story = v.story[v.latestStory];
            std::string line = FormatPlayTime(m_progress.play.totalSeconds) + " played";
            if (v.ambiguous)
                line += "   ·   Choose a slot in Guide";
            else if (!v.saveError && story.readable && !story.empty)
            {
                unsigned stars = 0;
                for (auto f : story.flags)
                    stars += std::popcount(giants_saves::Story::stars(f));
                line += fmt::format("   ·   Slot {}   ·   {} / 48 stars", v.latestStory + 1, stars);
            }
            else if (v.noSaveFiles)
                line = "Ready for your first adventure";
            c.txt(225, 309, 17, line, ice, .5f, 412);
            if (!active)
            {
                c.portal(691, 347, 280, ice);
                c.txt(691, 214, 26, "The portal is empty", ink, .5f, 380);
                if (c.action(542, 248, 298, flipped ? "Y" : "X", "Choose a Skylander"))
                {
                    changeSeat(0);
                    show(1);
                }
            }
            c.txt(225, 404, 18,
                v.saveError        ? v.saveStatus
                : !v.galleryWork.empty() ? v.galleryWork
                : ready || running ? progress
                                   : state.text,
                v.saveError ? gold : ink, .5f, 411);
            c.box(71, 426, 303, 6, edge, 3);
            if (fraction > 0)
                c.box(71, 426, 303 * fraction, 6, gold, 3);
            if (active && active->toy)
            {
                c.box(497, 389, 386, 54, navy, 14, edge);
                c.art(picture(ElementIconPath("giants", active->toy->element)), 509, 398, 36, 36);
                const auto copy = copyLabel(active, true);
                c.txt(554, copy.empty() ? 416 : 405, 21, figureName(active), ink, 0, 177);
                if (!copy.empty())
                    c.txt(554, 428, 16, copy, ice, 0, 177);
                c.txt(867, 416, 17, fmt::format("Lv {}  ·  {} gold", std::min(active->level, 15), active->stats.gold),
                    gold, 1, 144);
            }
            if (c.hit(20, 385, 410, 52))
            {
                if (v.saveError)
                {
                    ShowGameTab(GameTab::Manage, GameSection::Saves);
                    GoTo(Page::GameSettings);
                }
                else
                    GoTo(Page::Achievements);
            }
            if (recapVisible)
            {
                c.box(32, 65, 894, 48, navy, 12, gold);
                c.txt(473, 89, 17, v.recap, ink, .5f, 843);
                if (c.hit(32, 65, 894, 48))
                    v.recapUntil = 0;
            }
            if (tag(active, 22, "SKYLANDER", 216))
            {
                changeSeat(0);
                show(1);
            }
            if (tag(item, 316, item && item->toy && item->toy->category == Category::Mini ? "SIDEKICK" : "ITEM", 215))
            {
                changeSeat(1);
                show(1);
            }
            if (c.action(610, 476, 135, "…", "More") || key(ImGuiKey_GamepadBack))
                GoTo(Page::Play);
            if (c.action(755, 476, 181, flipped ? "X" : "Y", "Collection") || (flipped ? west : north))
                show(2);
        }
        else if (tab == 1)
        {
            auto editNames = [&]() {
                for (int i = 0; i < 3; i++)
                    snprintf(v.teamNames[i], sizeof(v.teamNames[i]), "%s", teamName(i).c_str());
                v.teamOpen = true;
            };
            auto portrait = [&]() {
                v.portrait = true;
                v.portraitSeat = 0;
                for (int i = 1; i <= 8; i++)
                    if (chosen && chosen->toy && chosen->toy->element == elements[i])
                        v.portraitSeat = i - 1;
            };
            auto openPicker = [&]() {
                v.picking = true;
                v.selectedFile.clear();
                changeOrder(0);
                m_busyFrames = 3;
            };
            if (seatsView)
            {
                c.txt(30, 95, 24, "On the portal", ink);
                c.txt(487, 95, 16, "LT / RT   Change slot", ice, 1, 210);
                bool action = accept;
                int focusSlot = (step || dy || dx) ? target + (step ? step : dy ? dy : dx) : target;
                const char* labels[] = { "SKYLANDER", "ITEM OR SIDEKICK" };
                for (int i = 0; i < 2; ++i)
                {
                    const auto* f = seat(i);
                    const bool filled = i < int(model.seats.size()) && !model.seats[i].empty();
                    const bool focus = i == target;
                    const float y = 146 + i * 134;
                    c.box(26, y - 20, 464, 120, focus ? IM_COL32(25, 51, 76, 247) : navy, 13, focus ? gold : edge,
                        focus ? 3 : 1);
                    if (f && f->toy)
                        c.art(face(f->toy, f->variant), 36, y - 5, 90, 90);
                    else
                    {
                        c.box(44, y + 15, 50, 50, navy, 25, focus ? gold : edge, 2);
                        c.txt(69, y + 39, 27, filled ? "?" : "+", focus ? gold : soft, .5f);
                    }
                    c.txt(139, y + 20, 17, labels[i], focus ? gold : ice, 0, 230);
                    c.txt(139, y + 54, 23,
                        f        ? figureName(f)
                        : filled ? "Unavailable"
                                 : "Empty",
                        filled ? ink : soft, 0, focus ? 213 : 327);
                    if (focus)
                    {
                        c.box(364, y + 18, 112, 44, gold, 9);
                        c.txt(420, y + 40, 18, filled ? "A   Clear" : "A   Add", navy, .5f, 102);
                        action |= c.hit(355, y - 20, 132, 120);
                    }
                    if (c.hit(26, y - 20, focus ? 327 : 464, 120) && !focus)
                        focusSlot = i;
                }
                if (!toy)
                {
                    c.portal(702, 332, 217, ice);
                    c.txt(702, 197, 27, occupied ? "Figure unavailable" : "Empty slot", ink, .5f, 377);
                    c.txt(702, 242, 18,
                        occupied      ? "Clear this slot to choose again."
                        : accessory ? "Add an item or a sidekick."
                                      : "Choose a Skylander to play.",
                        ice, .5f, 385);
                }
                if (!accessory)
                {
                    if (c.action(26, 405, 199, "Start", "Team names") || key(ImGuiKey_T) || key(ImGuiKey_GamepadStart))
                    {
                        editNames();
                        return;
                    }
                    if (c.action(237, 405, 253, "View", "Team & wheel") || key(ImGuiKey_GamepadBack))
                    {
                        portrait();
                        return;
                    }
                }
                else
                    c.txt(256, 427, 17, "Items and sidekicks share one slot.", soft, .5f, 450);
                if (c.action(24, 483, 125, "B", v.crewFromGuide ? "Guide" : "Home"))
                    Back();
                if (c.action(159, 483, 136, "+", "Toy Box"))
                    GoTo(Page::Collection);
                if (chosen && (c.action(305, 483, 139, "X", accessory ? "Edit" : "Inspect") || west))
                {
                    inspect();
                    return;
                }
                if (c.action(454, 483, 152, "Y", "Roster") || north)
                {
                    openPicker();
                    return;
                }
                // Finish drawing before moving. Never clear an old slot on the same
                // frame as a direction or trigger press.
                if (focusSlot != target)
                {
                    changeSeat(focusSlot);
                    m_busyFrames = 3;
                    return;
                }
                if (c.action(616, 483, 320, "A",
                        occupied      ? "Clear " + slotName
                        : accessory ? "Add item or sidekick"
                                      : "Add Skylander",
                        true) ||
                    action)
                {
                    if (OnlineSessionRunning() || m_online.launched || !model.CanEditSeats())
                        Toast("Use the in-game Toy Box while playing.");
                    else if (model.RealSeat(target))
                        Toast("Lift the real figure off the portal first.");
                    else if (!occupied)
                        openPicker();
                    else
                    {
                        cp.TakeOff(target);
                        if (model.seats[target].empty())
                        {
                            v.row = 0;
                            v.selectedFile.clear();
                            v.previewType = -1;
                            Toast(slotName + " cleared. Your collection is unchanged.");
                        }
                    }
                    return;
                }
            }
            else
            {
                int filterStep = step;
                c.txt(28, 95, 21, occupied ? "Roster" : "Add " + slotName, ink, 0, 145);
                if (!accessory)
                {
                    const char* orders[] = { "Recent", "Favorites" };
                    if (c.action(179, 74, 160, "RT", v.order < 2 ? std::string(orders[v.order]) : teamName(v.squad)))
                        filterStep = 1;
                    if (key(ImGuiKey_GamepadStart) || key(ImGuiKey_T))
                    {
                        editNames();
                        return;
                    }
                    if (key(ImGuiKey_GamepadBack))
                    {
                        portrait();
                        return;
                    }
                }
                if (copies.size() > 1)
                {
                    if (c.action(347, 74, 147, "L3", "Next copy") || key(ImGuiKey_GamepadL3))
                    {
                        const auto index = std::find(copies.begin(), copies.end(), chosen) - copies.begin();
                        auto* next = copies[(index + 1) % copies.size()];
                        v.selectedFile = next->file;
                        v.prefs[v.profile]["pick" + std::to_string(GiantsCharacter(next->type))] = next->file;
                        v.saveAt = now + 100;
                        v.previewType = -1;
                        return;
                    }
                }
                else if (!accessory)
                    c.txt(418, 95, 16, "LT / RT   Filter", soft, .5f, 148);
                int n = int(team.size()) + 1, begin = (v.row / 4) * 4, pages = (n + 3) / 4;
                for (int i = begin; i < std::min(begin + 4, n); i++)
                {
                    float y = 129 + 68 * (i - begin);
                    bool focus = i == v.row;
                    c.box(27, y, 467, 61, focus ? IM_COL32(49, 44, 34, 248) : navy, 9, focus ? gold : edge,
                        focus ? 3 : 1);
                    if (focus)
                        c.box(27, y + 10, 5, 41, gold, 2);
                    if (i == n - 1)
                    {
                        c.txt(51, y + 31, 19, "+    Browse collection", ink);
                        if (c.hit(27, y, 467, 61))
                            show(2);
                        continue;
                    }
                    auto* f = team[i];
                    c.art(face(f->toy, f->variant), 34, y + 5, 51, 51);
                    c.txt(96, y + 18, 20, figureName(f), ink, 0, 279);
                    auto nick = figures::NicknameUtf8(f->stats);
                    auto desc = nick.empty() ? elementName(f->toy->element) : nick;
                    if (HasProgress(*f))
                        desc += fmt::format("   ·   Lv {}", std::min(f->level, 15));
                    desc += copyLabel(f);
                    if (v.order == 0 && f->lastUsed.size() >= 10)
                        desc += "  ·  " + f->lastUsed.substr(5, 5);
                    c.txt(96, y + 42, 16, desc, focus ? gold : soft, 0, 278);
                    if (f == active)
                        c.txt(480, y + 18, 16, "Equipped", ice, 1);
                    if (f->favourite || pinned(f))
                        c.txt(480, y + 42, 15, pinned(f) ? teamName(v.squad) : "Favorite", gold, 1, 105);
                    if (c.hit(27, y, 467, 61))
                        v.row = i;
                }
                if (!chosen)
                {
                    c.txt(728, 202, 30,
                        accessory    ? "Items & sidekicks"
                        : v.order == 1 ? "Favorites"
                        : v.order >= 2 ? teamName(v.squad)
                                       : "Your lineup",
                        ink, .5f);
                    c.txt(728, 252, 18,
                        accessory    ? "Browse compatible items."
                        : v.order == 1 ? "Press Y on any owned figure."
                        : v.order >= 2 ? "Pin from Recent with R3."
                                       : "Browse the collection to add a figure.",
                        soft, .5f, 400);
                    c.txt(
                        728, 287, 17, accessory ? "B   Return to portal" : "LT / RT   Change filter", ice, .5f, 400);
                }
                if (pages > 1)
                {
                    c.box(27, 411, 137, 38, navy, 8, edge);
                    c.txt(95, 430, 17, fmt::format("<   {} / {}   >", begin / 4 + 1, pages), ink, .5f);
                    if (c.hit(27, 408, 67, 44))
                        v.row = ((begin / 4 + pages - 1) % pages) * 4;
                    if (c.hit(94, 408, 70, 44))
                        v.row = ((begin / 4 + 1) % pages) * 4;
                }
                else if ((accessory || !chosen) && c.action(27, 409, 137, "+", "Browse"))
                    show(2);
                if (!accessory)
                {
                    // Only fill vacant elements. Manual picks and live wheels are independent.
                    const bool autoRow = !chosen;
                    if ((pages == 1 && !autoRow && c.action(27, 409, 137, "+", "Auto team")) ||
                        (autoRow && c.action(173, 409, 161, "R3", "Auto team")) || key(ImGuiKey_U) ||
                        (autoRow && key(ImGuiKey_GamepadR3)))
                    {
                        int added = 0;
                        for (int e = 1; e <= 8; e++)
                        {
                            auto& pin = v.prefs[configTeam][ElementId(elements[e])];
                            const Figure* pick = nullptr;
                            for (auto& f : model.figures)
                            {
                                if (!f.toy || f.toy->element != elements[e] || !SeatAccepts(game->seats[target], f) ||
                                    model.Incompatible(f) || f.state == figures::AreaState::Damaged)
                                    continue;
                                if (f.file == pin)
                                {
                                    pick = nullptr;
                                    break;
                                }
                                if (f.lock.Busy() || f.realCopy)
                                    continue;
                                auto rank = [](const Figure& f) {
                                    return std::tuple(f.favourite, std::min(15, f.level), f.lastUsed);
                                };
                                if (!pick || rank(f) > rank(*pick))
                                    pick = &f;
                            }
                            if (pick)
                            {
                                pin = pick->file;
                                added++;
                            }
                        }
                        if (added && fullTeam())
                            award("first_team", "Eight elements   ·   Your first complete team");
                        changeOrder(2 + v.squad);
                        v.saveAt = now;
                        Toast(fmt::format("Team {}   ·   {} added   ·   Manual picks kept", v.squad + 1, added));
                    }
                    if ((!autoRow && c.action(173, 409, 161, "R3",
                                         fmt::format("{} team {}", pinned(chosen) ? "Unpin" : "Pin", v.squad + 1))) ||
                        (!autoRow && key(ImGuiKey_GamepadR3)))
                    {
                        if (chosen && chosen->toy && chosen->toy->element != Element::None)
                        {
                            auto& pin = v.prefs[configTeam][teamKey(chosen->toy)];
                            pin = pin == chosen->file ? "" : chosen->file;
                            if (!pin.empty() && fullTeam())
                                award("first_team", "Eight elements   ·   Your first complete team");
                            Toast(pin.empty() ? "Team slot cleared"
                                              : fmt::format("Team {}   ·   {}   ·   {}", v.squad + 1,
                                                    elementName(chosen->toy->element), figureName(chosen)));
                            v.saveAt = now;
                        }
                        else
                            Toast("Choose a Skylander to pin.");
                    }
                    if (c.action(344, 409, 150, "+", "Wheel " + std::to_string(v.squad + 1)))
                    {
                        v.undoWheel = false;
                        v.comparedWheel = GetWheel("giants", game->seats[target].id);
                        v.wheelConfirm = true;
                    }
                }
                else
                {
                    c.txt(335, 430, 17, "Items and sidekicks share a slot", soft, .5f, 301);
                }
                if (v.crewFromGuide)
                    c.txt(815, 129, 17, elementName(elements[v.crewElement]) + " crew", gold, .5f, 218);
                if (c.action(24, 483, 136, "B", v.crewFromGuide ? "Guide" : "Lineup"))
                    Back();
                if (c.action(170, 483, 150, "+", "Toy Box"))
                    GoTo(Page::Collection);
                if (c.action(330, 483, 144, "X", accessory ? "Edit" : "Inspect") || west)
                {
                    if (chosen)
                        inspect();
                    else
                        show(2);
                }
                if (c.action(484, 483, 183, "Y", chosen && chosen->favourite ? "Unfavorite" : "Favorite") || north)
                {
                    if (chosen)
                        favourite();
                    return;
                }
                if (!accessory && filterStep)
                {
                    changeOrder(v.order + filterStep);
                    v.selectedFile.clear();
                    m_busyFrames = 3;
                    return;
                }
                if (c.action(677, 483, 259, "A",
                        !chosen    ? "Browse collection"
                        : occupied ? "View " + slotName
                                   : "Add " + slotName,
                        true) ||
                    accept)
                {
                    if (!chosen)
                        show(2);
                    else if (occupied)
                        v.picking = false;
                    else
                        place();
                    return;
                }
            }
        }
        else
        {
            int page = v.card / 8, pages = std::max(1, (count + 7) / 8);
            if (!accessory)
                if (c.action(271, 76, 140, "-", "Progress"))
                {
                    v.progressElement = v.element;
                    v.progressOpen = true;
                }
            if (accessory)
                c.txt(35, 97, 23, "Items & sidekicks");
            else if (c.action(35, 76, 222, "Start", shelfNames[v.shelf], v.shelf != 0) || key(ImGuiKey_GamepadStart))
            {
                v.shelfOpen = true;
                v.facet = v.shelf;
                v.since = 0;
                return;
            }
            if (!count)
            {
                c.txt(300, 252, 25, "No matching Skylanders", gold, .5f);
                if (c.action(188, 315, 223, "X", "Clear filters") || west)
                {
                    v.element = v.shelf = v.card = 0;
                    v.prefs[v.profile]["shelf"] = "0";
                    v.saveAt = now + 1;
                    return;
                }
            }
            c.txt(431, 97, 19, "<", soft);
            c.txt(502, 97, 18, fmt::format("{} / {}", page + 1, pages), ink, .5f);
            c.txt(574, 97, 19, ">", soft, 1);
            if (c.hit(413, 72, 65, 46))
                v.card = ((page + pages - 1) % pages) * 8;
            if (c.hit(528, 72, 65, 46))
                v.card = ((page + 1) % pages) * 8;
            if (accessory)
                c.txt(35, 143, 18, "Choose an accessory for your shared slot.", ice);
            else
                for (int i = 0; i < 9; i++)
                {
                    float x = 35 + i * 60;
                    c.box(
                        x, 126, 50, 32, i == v.element ? gold : navy, 16, i == v.element && v.filters ? ink : edge, 2);
                    if (!i)
                        c.txt(x + 25, 142, 15, "All", i == v.element ? navy : ink, .5f);
                    else
                        c.art(picture(ElementIconPath("giants", elements[i])), x + 12, 129, 26, 26);
                    if (c.hit(x, 123, 50, 38))
                    {
                        v.element = i;
                        v.card = 0;
                        v.filters = false;
                    }
                }
            const bool book = !accessory && count && SettingInt(m_config,"odin","album",1);
            if (book) {
                // Two facing leaves, stitched spine, individual portrait mounts.
                c.box(19,164,579,282,IM_COL32(54,31,24,255),13,IM_COL32(159,108,53,255),2);
                for(int side=0;side<2;side++) {
                    float x=25+286*side;
                    c.box(x,173,281,270,IM_COL32(153,110,62,255),7);
                    c.box(x,170,281,270,IM_COL32(212,174,104,255),7);
                    c.box(x,167,281,270,IM_COL32(246,222,166,255),7);
                    for(int k=0;k<4;k++) {
                        float u=side ? x+k*3 : x+278-k*3;
                        c.box(u,171,3,262,IM_COL32(89,43,16,92-21*k));
                    }
                }
                for(int n=0;n<10;n++) c.box(303,181+27*n,11,4,gold,2);
            }
            for (int k = 0; k < 8 && page * 8 + k < count; ++k)
            {
                int i = page * 8 + k;
                const Toy* t = list[i];
                float x = book ? 32 + (k%4)/2*286 + 132*(k%2) : 35 + 137 * (k % 4);
                float y = book ? 176 + 129 * (k/4) : 172 + 133 * (k/4);
                bool focus = i == v.card && !v.filters, on = active && active->toy == t;
                Color color = ui::Col(ElementRgb(t->element));
                c.box(x, y, 126, 122, navy, 10);
                c.box(x, y, 126, 122, (color & 0xffffff) | 0x57000000, 10,
                    focus ? gold
                    : on  ? ice
                          : edge,
                    focus ? 3.5f : 1);
                const Figure* owned = nullptr;
                for (auto* f : team)
                    if (f->toy == t && fitsShelf(f))
                    {
                        owned = (toy == t && chosen) ? chosen : f;
                        break;
                    }
                d->AddRectFilledMultiColor(c.pt(x + 5, y + 5), c.pt(x + 121, y + 95), 0, 0,
                    (color & 0xffffff) | 0x99000000, (color & 0xffffff) | 0x99000000);
                if (book && !owned) {
                    c.box(x+4,y+4,118,88,IM_COL32(167,183,184,240),6);
                    c.art(face(t),17+x,y+3,92,88,IM_COL32(17,32,49,246));
                    c.txt(x+109,y+18,20,"?",navy,.5f);
                } else c.art(face(t, owned ? owned->variant : 0), 17 + x, y + 3, 92, 92);
                if (t->element != Element::None)
                    c.art(picture(ElementIconPath("giants", t->element)), x + 6, y + 6, 23, 23);
                if (owned && HasProgress(*owned))
                {
                    c.box(x + 5, y + 68, 52, 23, navy, 7);
                    c.txt(x + 31, y + 79, 15, fmt::format("Lv {}", std::min(15, owned->level)), gold, .5f, 46);
                }
                c.txt(x + 63, y + 105, 17, chosen && chosen->toy == t ? figureName(chosen) : t->name, ink, .5f, 117);
                if (std::any_of(team.begin(), team.end(), [&](auto* f) { return f->toy == t && f->favourite; }))
                    c.txt(x + 108, y + 78, 20, "+", gold, .5f);
                if (on)
                {
                    d->AddCircleFilled(c.pt(x + 110, y + 15), 9 * c.s, ice);
                    d->AddLine(c.pt(x + 106, y + 15), c.pt(x + 109, y + 18), navy, 2 * c.s);
                    d->AddLine(c.pt(x + 109, y + 18), c.pt(x + 114, y + 12), navy, 2 * c.s);
                }
                if (c.hit(x, y, 126, 122))
                {
                    v.card = i;
                    v.filters = false;
                }
            }
            if (c.action(24, 483, 140, "B", v.fromMuseum ? "Museum" : v.priorTab == 1 ? "Lineup" : "Home"))
                Back();
            if (c.action(174, 483, 142, "+", "Toy Box"))
                GoTo(Page::Collection);
            if (c.action(326, 483, 145, "X", !accessory ? "Inspect" : chosen ? "Edit" : "Lineup") || west)
            {
                if (!accessory || chosen)
                    inspect();
                else if (accessory)
                    show(1);
                else if (toy)
                    PlayCue(toy);
                return;
            }
            if (c.action(481, 483, 179, "Y", chosen ? (chosen->favourite ? "Unfavorite" : "Favorite") : "Versions") ||
                north)
            {
                if (chosen)
                    favourite();
                else
                    add();
                return;
            }
            if (occupied)
            {
                if (c.action(670, 483, 266, "A",
                        chosen == active && chosen ? "Equipped · Lineup"
                                                     : "Open Lineup",
                        true) ||
                    (accept && !filtering && !v.filters))
                {
                    show(1);
                }
                v.since = 0;
            }
            else
            {
                bool tap = c.action(670, 483, 266, "A",
                    !chosen       ? "Hold to equip"
                    : accessory ? "Equip item"
                                  : "Add Skylander",
                    true);
                const bool touch = ImGui::IsItemActive() && ImGui::IsItemHovered();
                const bool down =
                    touch || (!m_pagesTaken && !m_backTaken &&
                                 !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) &&
                                 (ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown) || ImGui::IsKeyDown(ImGuiKey_Enter)));
                if (v.held)
                {
                    if (!down)
                        v.held = false;
                    return;
                }
                if (chosen)
                {
                    v.since = 0;
                    if (tap || (accept && !filtering && !v.filters))
                        place();
                }
                else if (toy && !filtering && !v.filters)
                {
                    if (down)
                    {
                        // A button held while leaving a dialog or switching filters cannot create a figure.
                        if (!touch && !accept && (!v.since || v.pressedCard != toy->type))
                        {
                            v.since = 0;
                            return;
                        }
                        if (!v.since || v.pressedCard != toy->type)
                        {
                            v.since = now;
                            v.pressedCard = toy->type;
                        }
                        float held = std::min(1.f, (now - v.since) / 650.f);
                        c.box(675, 521, 256 * held, 5, ice, 2);
                        m_busyFrames = 3;
                        if (held >= 1)
                        {
                            v.since = 0;
                            add(true);
                            v.held = true;
                        }
                    }
                    else
                    {
                        if (tap || (v.since && v.pressedCard == toy->type &&
                                       (ImGui::IsKeyReleased(ImGuiKey_Enter) ||
                                           ImGui::IsKeyReleased(ImGuiKey_GamepadFaceDown))))
                            add();
                        v.since = 0;
                    }
                }
            }
        }

        if (v.lastTab != tab)
        {
            v.lastTab = tab;
            v.tabSince = now;
        }
        if (!ui::Ctx().reduceMotion && !v.safeMode && !v.wake)
            v.wake = now + 85;
        if (!ui::Ctx().reduceMotion && !v.safeMode && now - v.tabSince < 150)
        {
            int opacity = int(110 * (1.f - (now - v.tabSince) / 150.f));
            d->AddRectFilled({ 0, 0 }, c.screen, IM_COL32(5, 18, 43, opacity));
            v.wake = now + 16;
        }
    }
}
