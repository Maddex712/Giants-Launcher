// Run locally with the user's prepared portal cache, then copy private/poses.
#include "launcher/ui/giants_portal.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <filesystem>
#include <iostream>
namespace fs = std::filesystem;
int main(int argc, char**)
{
    fs::create_directories("private/poses");
    int count = 0;
    for (auto& it : fs::directory_iterator("private/portal"))
    {
        auto id = it.path().stem().string();
        if (it.path().extension() != ".portal" || id.find_first_not_of("0123456789") != std::string::npos)
            continue;
        launcher_ui::GiantsPortal a;
        if (!a.load(std::stoi(id), it.path().string()))
            return 1;
        a.render(a.spawn + .5f);
        if (!stbi_write_png(("private/poses/" + id + ".png").c_str(), a.W, a.H, 4, a.pixels.data(), a.W * 4))
            return 1;
        count++;
    }
    std::cout << count << " original idle poses\n";
    return count != (argc == 2 ? 1 : 67);
}
