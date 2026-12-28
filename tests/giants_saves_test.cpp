#include "launcher/ui/giants_saves.h"
#include <cassert>
#include <iostream>
using namespace launcher_ui::giants_saves;
int main(int argc, char** argv)
{
    int selected = -1;
    for (int i = 0; i < 4; ++i)
    {
        selected = nextSlot(selected);
        assert(selected == i);
    }
    assert(nextSlot(selected) == -1);
    std::cout << "Auto and all four explicit story slots are reachable\n";
    auto seal = [](std::string& slot) {
        unsigned hash = 0x811c9dc5;
        for (unsigned char c : std::string_view(slot).substr(0, 712))
            hash = (hash ^ c) * 0x01000193u;
        for (int i = 0; i < 4; i++)
            slot[712 + i] = char(hash >> (24 - 8 * i));
    };
    // Assemble words independently, spanning the 32-bit boundaries. Deliberately
    // vary each chapter so an offset or record-stride error cannot pass.
    for (unsigned sample = 0; sample < 4096; sample++)
    {
        std::string slot(716, 0);
        slot[4] = 7;
        slot[10] = 0x38;
        uint32_t words[8]{};
        for (unsigned chapter = 0; chapter < 16; chapter++)
        {
            const auto value = (sample + chapter * 313) & 4095;
            const unsigned shift = 9 + chapter * 12;
            uint64_t pair = uint64_t(value) << (shift % 32);
            words[shift / 32] |= uint32_t(pair);
            words[shift / 32 + 1] |= uint32_t(pair >> 32);
        }
        for (int j = 0; j < 7; ++j)
            for (int i = 0; i < 4; i++)
                slot[0x198 + 4 * j + i] = char(words[j] >> (24 - 8 * i));
        seal(slot);
        auto story = Story::decode(slot);
        assert(story.readable);
        for (unsigned chapter = 0; chapter < 16; chapter++)
        {
            const auto value = (sample + chapter * 313) & 4095;
            assert(story.flags[chapter] == value);
            bool dares = (value & 64) && (value & 128) && (value & 256) && (value & 512);
            assert(Story::stars(story.flags[chapter]) == (value % 2 + 2 * dares + 4 * bool(value & 1024)));
        }
        slot[4] = 8;
        seal(slot);
        assert(!Story::decode(slot).readable);
    }
    std::cout << "65536 chapter field and star combinations passed\n";
    int n = 0;
    for (int i = 1; i < argc; i++)
    {
        auto r = scan(argv[i], i > 1);
        if (i == 1)
            assert(r.safe() && r.checked == 5);
        for (auto& p : std::filesystem::recursive_directory_iterator(argv[i]))
        {
            if (p.path().extension() != ".xsg")
                continue;
            std::ifstream f(p.path(), std::ios::binary);
            std::string bytes{ std::istreambuf_iterator<char>(f), {} };
            bool header = p.path().stem() == "Save_Header";
            assert(valid(bytes, header));
            if (!header)
            {
                const auto story = Story::decode(bytes);
                assert(story.readable);
                if (i == 1)
                    std::cout << p.path().stem() << " first field " << story.flags[0] << " empty " << story.empty
                              << "\n";
                if (story.empty)
                    for (auto f : story.flags)
                        assert(!f);
            }
            ++n;
            for (char& b : bytes)
            {
                b ^= 8;
                assert(!valid(bytes, header));
                assert(!Story::decode(bytes).readable);
                b ^= 8;
            }
            bytes.pop_back();
            assert(!valid(bytes, header));
        }
    }
    std::cout << n << " valid records, mutations and truncations rejected\n";
    return n ? 0 : 1;
}
