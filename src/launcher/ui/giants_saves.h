#pragma once
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <cstdint>

namespace launcher_ui::giants_saves
{
    // Read only. Same big-endian record layout as Forge's Giants slot fixtures.
    inline bool valid(std::string_view bytes, bool header)
    {
        if (bytes.size() != (header ? 40 : 716))
            return false;
        uint32_t h = 0x811c9dc5;
        for (unsigned char x : bytes.substr(0, bytes.size() - 4))
            h = (h ^ x) * 0x01000193u;
        for (unsigned char x : bytes.substr(bytes.size() - 4))
        {
            if (uint8_t(h >> 24) != x)
                return false;
            h <<= 8;
        }
        return true;
    }
    // Giants v7 console saves pack fields low bit first in big-endian words.
    // "Define All Save Params" places 20 x 12 level flags before the objective
    // and area arrays. The last four records belong to expansion adventures.
    struct Story
    {
        bool readable = false, empty = false;
        std::array<uint16_t, 16> flags{};
        static unsigned stars(unsigned field)
        {
            // Save - Get Adventure Stars requires all four completion tests.
            return (field & 1) | ((field & 0x3c0) == 0x3c0 ? 2u : 0u) | ((field >> 8) & 4);
        }
        static Story decode(std::string_view bytes)
        {
            Story result;
            if (!valid(bytes, false) || uint8_t(bytes[4]) != 7 || uint8_t(bytes[10]) != 0x38)
                return result;
            result.readable = true;
            result.empty = bytes.substr(712) == "\x19\x8e\x49\xea";
            for (unsigned i = 0; i < result.flags.size(); ++i)
                for (unsigned j = 0; j < 12; ++j)
                {
                    const unsigned bit = 3273 + 12 * i + j;
                    const auto byte = uint8_t(bytes[(bit / 8) ^ 3]);
                    result.flags[i] |= ((byte >> (bit % 8)) & 1u) << j;
                }
            return result;
        }
    };
    // Auto is a separate choice. In a timestamp tie the player must be able
    // to explicitly select either record, including the last one scanned.
    constexpr int nextSlot(int selected)
    {
        return selected >= 3 ? -1 : selected + 1;
    }
    struct Report
    {
        int checked = 0, failed = 0;
        std::array<Story, 4> slots{};
        std::string issue;
        bool safe() const { return checked > 0 && !failed; }
    };
    inline Report scan(const std::filesystem::path& root, bool backup = false)
    {
        Report status;
        std::error_code ec;
        for (int i = 0; i <= 4; ++i)
        {
            auto name = i ? "Save_Slot_" + std::to_string(i) : "Save_Header";
            auto path = root / "00000001" / name / (name + ".xsg");
            if (!std::filesystem::exists(path, ec) && !ec)
                continue;
            ++status.checked;
            std::ifstream f(path, std::ios::binary);
            char bytes[717];
            f.read(bytes, sizeof bytes);
            if (i && !f.bad() && !backup)
                status.slots[i - 1] = Story::decode({ bytes, size_t(f.gcount()) });
            if (f.bad() || !valid({ bytes, size_t(f.gcount()) }, !i))
            {
                ++status.failed;
                if (!status.issue.empty())
                    status.issue += ", ";
                status.issue += i ? "Slot " + std::to_string(i) : "Header";
            }
        }
        if (!backup && status.checked && status.checked < 5)
        {
            if (!status.issue.empty())
                status.issue += ", ";
            status.issue += "missing files";
            ++status.failed;
        }
        return status;
    }
}
