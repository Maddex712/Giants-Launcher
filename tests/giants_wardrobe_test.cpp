#include "launcher/ui/giants_portal.h"
#include <filesystem>
#include <iostream>
using launcher_ui::GiantsPortal;
int main(int argc, char** argv)
{
    std::filesystem::path root = argc > 1 ? argv[1] : "private/portal";
    int combinations = 0;
    float smallest = 1;
    for (auto& path : std::filesystem::directory_iterator(root))
    {
        auto id = path.path().stem().string();
        if (path.path().extension() != ".portal" || id.find_first_not_of("0123456789") != std::string::npos)
            continue;
        GiantsPortal model;
        if (!model.load(std::stoi(id), path.path().string()))
            return 1;
        for (int hat = 1; hat <= 96; ++hat)
        {
            model.equip(hat, 0);
            if (model.hat.parts.empty() || model.hat.pose.size() != 12 * (model.spawn + model.idle) ||
                model.outfitFit <= 0)
            {
                std::cerr << id << " missing hat " << hat << "\n";
                return 1;
            }
            smallest = std::min(smallest, model.outfitFit);
            // Compare at exactly the same camera scale, yaw and idle time.
            // An empty prop or one behind the body must not pass on file presence alone.
            model.yaw = -.32f;
            model.render(model.spawn);
            auto withHat = model.depth;
            decltype(model.hat.parts) parts;
            std::swap(parts, model.hat.parts);
            model.render(model.spawn);
            std::swap(parts, model.hat.parts);
            if (withHat == model.depth)
            {
                std::cerr << "Invisible attachment " << id << " hat " << hat << "\n";
                return 1;
            }
            if (hat == 1 || hat == 96)
            {
                auto fit = model.outfitFit;
                for (int i = 0; i < 8; ++i)
                {
                    model.yaw = i * .785398f;
                    model.render(model.spawn + i);
                    if (model.outfitFit != fit)
                        return 1;
                }
            }
            ++combinations;
        }
        model.equip(0, 0);
        if (model.outfitFit != 1 || !model.hat.parts.empty())
            return 1;
        if (model.type == 107)
            for (auto upgrade : { 32, 257 })
            {
                model.equip(0, upgrade);
                if (model.equipment.empty())
                    return 1;
                model.render(model.spawn);
            }
    }
    std::cout << combinations << " visible attachments. Minimum scale factor " << smallest << "\n";
    return combinations == 67 * 96 ? 0 : 1;
}
