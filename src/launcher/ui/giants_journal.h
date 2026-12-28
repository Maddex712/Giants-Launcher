#pragma once
#include "giants_saves.h"
#include <bit>
#include <map>
#include <string>
#include <vector>

namespace launcher_ui::journal
{
    struct Copy
    {
        std::string name, lastUse, lastBackup;
        unsigned level = 0, upgrades = 0, seconds = 0;
    };
    struct Snapshot
    {
        std::string profile;
        std::map<std::string, Copy> figures;
        giants_saves::Report story;
    };
    struct Changes
    {
        int slot = -1;
        unsigned gained = 0;
        bool firstTriple = false;
        std::map<std::string, std::string> earned;
        std::vector<std::string> players;
    };
    // Compare one clean session. A tied slot, unsupported save, rollback or new
    // figure file can never be treated as a successful in-game purchase.
    inline Changes compare(const Snapshot& before, const Snapshot& after)
    {
        Changes out;
        if (before.profile.empty() || before.profile != after.profile)
            return out;
        if (before.story.safe() && after.story.safe())
        {
            bool ambiguous = false;
            for (int s = 0; s < 4; s++)
            {
                auto& a = before.story.slots[s];
                auto& b = after.story.slots[s];
                if (!a.readable || !b.readable)
                {
                    ambiguous = true;
                    break;
                }
                if (a.flags == b.flags && a.empty == b.empty)
                    continue;
                if (out.slot >= 0 || b.empty)
                {
                    ambiguous = true;
                    break;
                }
                out.slot = s;
                for (int i = 0; i < 16; i++)
                {
                    unsigned old = a.empty ? 0 : a.stars(a.flags[i]), now = b.stars(b.flags[i]);
                    if (old & ~now)
                        ambiguous = true;
                    out.gained += std::popcount(now & ~old);
                    if (now == 7 && old != 7)
                        out.firstTriple = true;
                }
            }
            if (ambiguous)
                out = {};
        }
        for (auto& [key, now] : after.figures)
        {
            auto it = before.figures.find(key);
            if (it == before.figures.end())
                continue;
            auto& old = it->second;
            if (now.seconds <= old.seconds || old.lastBackup != now.lastBackup || old.level > now.level ||
                now.lastUse.empty())
                continue;
            out.players.push_back(key);
            std::string text;
            if (old.level < now.level)
                text = "Level " + std::to_string(now.level);
            unsigned gained = std::popcount((now.upgrades & 0x7fcU) & ~old.upgrades);
            if (gained && !(old.upgrades & ~now.upgrades & 0x7fcU))
                text += (text.empty() ? "" : "   ·   ") + std::to_string(gained) +
                        (gained == 1 ? " new upgrade" : " new upgrades");
            if (!text.empty())
                out.earned[key] = text;
        }
        return out;
    }
}
