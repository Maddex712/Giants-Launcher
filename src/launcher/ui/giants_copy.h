#pragma once
#include <string>

// Works with both the launcher and Forge figure records. Keep the suffix
// visible even when a long display name or translated detail gets clipped.
namespace giants_copy
{
    template <class Figure, class List>
    std::string label(const Figure& f, const List& shelf)
    {
        const auto tail = [](const auto& item) {
            return item.serial.substr(item.serial.size() > 4 ? item.serial.size() - 4 : 0);
        };
        bool multiple = false, collision = false;
        int copy = 1;
        for (const auto& other : shelf)
        {
            if (other.type != f.type || other.variant != f.variant || other.path == f.path)
                continue;
            multiple = true;
            collision |= tail(other) == tail(f);
            if (other.path.size() < f.path.size() || (other.path.size() == f.path.size() && other.path < f.path))
                ++copy;
        }
        if (!multiple)
            return {};
        if (collision || f.serial.empty())
            return "Copy " + std::to_string(copy);
        return "#" + tail(f);
    }
}
