// A game's achievements (the Achievements button on its Play page): the list the disc check cached, what the game recorded as
// unlocked, and the play time (game_progress.h). docs/launcher_ui.md, "Achievements and play time".
#include "launcher/ui/launcher_app.h"
#include "launcher/ui/giants_saves.h"
#include "shared/collection/datadir.h"
#include "launcher/game_progress.h"
#include <algorithm>
#include <ctime>
#include <fmt/format.h>

namespace launcher_ui
{
    namespace
    {
        constexpr float Picture =
            ui::height::Large - 2 * ui::space::XXS; // an achievement's picture, as a list row's image
        constexpr double RefreshMs = 1500;
    }

    // The progress of the shown game and the launcher's language, read again every 1.5 s (the game may be running and unlocking).
    void App::RefreshProgress(bool force)
    {
        const uint64_t now = SDL_GetTicks();
        if (!force && m_progressSlot == m_s && m_progressLanguage == i18n::Current() && now - m_progressAt < RefreshMs)
            return;
        // Only trust chapter names that exist in the disc's level catalogue.
        const auto player = progress::Folder("giants");
        auto level = savebackup::ReadFile(player / "odin-last-level.txt");
        if (level.empty())
            level = discordpresence::ParseGameStatus(savebackup::ReadFile(player / "presence.txt")).level;
        m_giants.chapter.clear();
        m_giants.scene=0;
        if (level.starts_with("level_"))
        {
            auto name = discordpresence::LevelName(savebackup::ReadFile(datadir::Game("giants") / "levels.json"),
                level, i18n::Current());
            if (!name.empty()) {
                m_giants.chapter = "Last played  ·  " + name;
                if(level.size()>=9 && level.substr(6,3).find_first_not_of("0123456789")==std::string::npos)
                    m_giants.scene=std::atoi(level.substr(6,3).c_str());
            }
        }
        // The slot most recently written is observable. An equally recent
        // pair of slots (for instance after import) is ambiguous.
        m_giants.recentSlot.clear();
        namespace fs=std::filesystem;
        std::error_code ec;
        m_giants.visited.clear();
        for (int id=200;id<=215;++id)
            if(id==m_giants.scene || fs::is_regular_file(player/("odin-visited-"+std::to_string(id)),ec))
                m_giants.visited.insert(id);
        auto report=giants_saves::scan(savebackup::Root("giants"));
        m_giants.saveError=report.failed>0;
        m_giants.noSaveFiles=report.checked==0 && !m_giants.saveError;
        m_giants.saveStatus=report.failed?"Check saves · "+report.issue:
            report.checked?std::to_string(report.checked)+" save files verified":"No save files yet";
        m_giants.story=report.slots;
        m_giants.latestStory=0;
        m_giants.ambiguous=false;
        m_giants.lastRead=now;
        auto storyTime=fs::file_time_type::min();
        auto dir=savebackup::Root("giants")/"00000001";
        for(int i=1;i<=4;i++){
            const auto slot="Save_Slot_"+std::to_string(i);
            auto stamp=fs::last_write_time(dir/slot/(slot+".xsg"),ec);
            if(!ec && report.slots[i-1].readable && !report.slots[i-1].empty && stamp>=storyTime){
                m_giants.ambiguous=stamp==storyTime;
                storyTime=stamp;
                m_giants.latestStory=i-1;
            }
        }
        // Restoring a snapshot writes empty slots too. Match Home and never
        // present the last copied empty file as the last played story.
        if (!m_giants.ambiguous && storyTime != fs::file_time_type::min())
            m_giants.recentSlot = "Last saved in slot " + std::to_string(m_giants.latestStory + 1);
        m_progress = ReadGameProgress(m_s->game.id, i18n::Current());
        m_progressSlot = m_s;
        m_progressLanguage = i18n::Current();
        m_progressAt = now;
    }

    const ArtTexture* App::AchievementIcon(const std::filesystem::path& image)
    {
        if (image.empty())
            return nullptr;
        const std::string key = datadir::Text(image);
        auto found = m_achievementIcons.find(key);
        if (found == m_achievementIcons.end())
            found = m_achievementIcons.emplace(key, LoadArt(m_renderer, key, false)).first;
        return found->second ? &found->second : nullptr;
    }

    // A settings page's frame (the game's name, Back), one card: the totals over a bar, the play time, then a row per
    // achievement: its picture, its name over its description, its score on the name's baseline and the day it was unlocked
    // under it. The rows are not pressed: the keyboard's and the pad's up and down scroll the page.
    void App::DrawAchievements()
    {
        RefreshProgress();
        const GameProgress& progress = m_progress;
        BeginSettingsPage("##achievementscolumn", Tr("Achievements"), ShortGameName(m_s->game.id).c_str(), true,
            true); // the D-pad scrolls the list
        if (!ImGui::IsAnyItemActive())
        {
            const float step = ui::height::Large;
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown))
                ImGui::SetScrollY(ImGui::GetScrollY() + step);
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp))
                ImGui::SetScrollY(ImGui::GetScrollY() - step);
        }
        BeginCard("##achievements", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY);
        if (!progress.hasList)
        {
            ui::SectionHeader(Tr("Achievements"), Tr("Appears once the game's disc is checked."), false);
            EndCard();
            EndSettingsPage();
            return;
        }
        // The page's caption names it: the heading is the count, the score at its right.
        const ImVec2 head = ImGui::GetCursorScreenPos();
        const float headW = ImGui::GetContentRegionAvail().x;
        ui::SectionHeader(Tf("{} of {} unlocked", progress.unlocked, progress.rows.size()).c_str(), nullptr, false);
        const std::string total = Tf("{} of {} G", progress.gamerscore, progress.totalGamerscore);
        ui::PushText(ui::TextStyle::Caption);
        ui::DrawText(ImGui::GetWindowDrawList(),
            ImVec2(head.x + headW - ImGui::CalcTextSize(total.c_str()).x,
                head.y + ui::CapMiddle(ui::TextStyle::Title) - ui::CapMiddle(ui::TextStyle::Caption)),
            ui::Col(ui::color::Dim), total.c_str());
        ui::PopText();
        ImGui::Dummy(ImVec2(0, ui::space::XXS));
        ui::ProgressBar(
            progress.totalGamerscore > 0 ? float(progress.gamerscore) / float(progress.totalGamerscore) : 0.0f);

        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float cardWidth = ImGui::GetContentRegionAvail().x;
        const float rightW = 4 * ui::height::Small; // the score and the date
        const float textX = Picture + ui::space::M, textW = cardWidth - textX - rightW - ui::space::M;
        // A settings table's rows: its padding and least height, each hairline on the edge between two rows.
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0));
        for (size_t i = 0; i < progress.rows.size(); i++)
        {
            const AchievementRow& row = progress.rows[i];
            const float descriptionH =
                ui::TextSize(ui::TextStyle::Caption, row.description.c_str(), nullptr, false, textW).y;
            const float blockH = ui::type::Body + ui::space::XXS + descriptionH;
            const float rowH = std::max(ui::height::Large, std::max(Picture, blockH) + 2 * ui::space::S);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(cardWidth, rowH));
            if (i > 0)
                draw->AddLine(ImVec2(at.x, at.y + 0.5f), ImVec2(at.x + cardWidth, at.y + 0.5f),
                    ui::Col(ui::color::Hairline, 110.0f / 255), ui::stroke::Hairline);

            // The picture (a locked one dimmed) and the text, each centred on the row.
            const float pictureTop = std::round(at.y + (rowH - Picture) / 2),
                        top = std::round(at.y + (rowH - blockH) / 2);
            if (const ArtTexture* icon = AchievementIcon(row.image))
                draw->AddImageRounded(Ref(icon->texture), ImVec2(at.x, pictureTop),
                    ImVec2(at.x + Picture, pictureTop + Picture), icon->uv0, icon->uv1,
                    row.unlocked ? IM_COL32_WHITE : IM_COL32(90, 90, 98, 255), ui::radius::Control);
            else
                draw->AddRectFilled(ImVec2(at.x, pictureTop), ImVec2(at.x + Picture, pictureTop + Picture),
                    ui::Col(ui::color::Inset), ui::radius::Control);
            ui::PushText(ui::TextStyle::Body, true);
            ui::DrawText(draw, ImVec2(at.x + textX, top), ui::Col(row.unlocked ? ui::color::Ink : ui::color::Dim),
                ui::Ellipsize(row.name.c_str(), textW).c_str());
            ui::PopText();
            ui::PushText(ui::TextStyle::Caption);
            draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                ImVec2(at.x + textX, top + ui::type::Body + ui::space::XXS),
                ui::Col(row.unlocked ? ui::color::InkSoft : ui::color::Dim), row.description.c_str(), nullptr, textW);
            ui::PopText();

            // The score on the name's baseline, the day under it on the description's first line.
            const std::string score = fmt::format("{} G", row.gamerscore);
            const float right = at.x + cardWidth, baseline = top + ui::Baseline(ui::TextStyle::Body, true);
            ui::PushText(ui::TextStyle::Body, true);
            ui::DrawText(draw,
                ImVec2(
                    right - ImGui::CalcTextSize(score.c_str()).x, baseline - ui::Baseline(ui::TextStyle::Body, true)),
                ui::Col(row.unlocked ? ui::color::AccentFill : ui::color::Dim), score.c_str());
            ui::PopText();
            const std::string day = !row.unlocked  ? std::string(Tr("Locked"))
                                    : row.time > 0 ? ui::FormatDate(row.time)
                                                   : std::string();
            if (!day.empty())
            {
                ui::PushText(ui::TextStyle::Caption);
                ui::DrawText(draw,
                    ImVec2(right - ImGui::CalcTextSize(day.c_str()).x, top + ui::type::Body + ui::space::XXS),
                    ui::Col(row.unlocked ? ui::color::InkSoft : ui::color::Dim), day.c_str());
                ui::PopText();
            }
        }
        ImGui::PopStyleVar();
        EndCard();
        if (m_testAchievements && m_testStep >= 3)
            ImGui::SetScrollY(ImGui::GetScrollMaxY()); // the screenshot test's last rows
        EndSettingsPage();
    }
}
