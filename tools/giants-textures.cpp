// Read the owner's original Xbox 360 diffuse maps with the launcher's Alchemy reader.
#include "alchemy_archive.h"
#include <fstream>
#include <iostream>
int main(int argc, char** argv)
{
    if (argc != 3)
        return 2;
    std::ifstream stream(argv[1], std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(stream)), {});
    auto file = art::alchemy::IgzFile::Parse(std::move(bytes));
    if (!file)
        return 1;
    for (auto& pic : file->Pictures())
    {
        art::Image im;
        bool ok = art::alchemy::DecodePicture(*file, pic, im);
        std::cout << pic.object << " " << pic.width << " " << pic.height << " " << std::hex << pic.format << std::dec
                  << " " << ok << " " << pic.name << "\n";
        if (ok)
            std::ofstream(std::string(argv[2]) + "/" + std::to_string(pic.object), std::ios::binary)
                .write((char*)im.rgba.data(), im.rgba.size() * 4);
    }
}
