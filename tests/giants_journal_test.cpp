#include "launcher/ui/giants_journal.h"
#include "launcher/ui/giants_copy.h"
#include <cassert>
#include <iostream>
using namespace launcher_ui;
int main()
{
    struct Record
    {
        std::string serial, path;
        unsigned type = 105, variant = 0;
    };
    std::vector<Record> shelf = { { "00000001", "Hot Dog.sky" }, { "00000002", "Hot Dog (2).sky" } };
    assert(giants_copy::label(shelf[0], shelf) == "#0001");
    assert(giants_copy::label(shelf[1], shelf) == "#0002");
    shelf[1].serial = "12340001";
    assert(giants_copy::label(shelf[0], shelf) == "Copy 1");
    assert(giants_copy::label(shelf[1], shelf) == "Copy 2");
    shelf[1].variant++;
    assert(giants_copy::label(shelf[0], shelf).empty());
    journal::Snapshot a;
    a.profile = "test";
    a.story.checked = 5;
    for (auto& s : a.story.slots)
        s.readable = true;
    a.figures["copy1"] = { "Molten Hot Dog", "2026-12-24", "", 2, 0, 9 };
    a.figures["copy2"] = a.figures["copy1"];
    auto b = a;
    b.story.slots[1].flags[3] = 0x7c1;
    b.figures["copy1"].level = 3;
    b.figures["copy1"].upgrades = 8;
    b.figures["copy1"].seconds = 12;
    auto change = journal::compare(a, b);
    assert(change.firstTriple && change.slot == 1 && change.gained == 3 && change.earned.size() == 1 &&
           change.earned.count("copy1"));
    assert(!journal::compare(b, a).gained);
    b.figures["copy1"].lastBackup = "created";
    assert(journal::compare(a, b).earned.empty());
    b.story.slots[3].flags[1] = 1;
    assert(!journal::compare(a, b).gained);
    b.story.slots[3].flags[1] = 0;
    b.story.slots[3].readable = false;
    assert(!journal::compare(a, b).gained);
    b.story.slots[3].readable = true;
    b.profile = "other";
    assert(journal::compare(a, b).players.empty() && !journal::compare(a, b).gained);
    std::cout << "Journal: slot changes, rollbacks, profiles, copies and edits passed\n";
}
