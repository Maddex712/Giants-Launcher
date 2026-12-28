#include "giants_portal.h"
#include <cstdio>
int main(int argc, char** argv)
{
    launcher_ui::GiantsPortal p;
    if (argc != 2 || !p.load(0, argv[1]))
        return 1;
    p.yaw = -.36f;
    p.render(1);
    fwrite(p.pixels.data(), 4, p.pixels.size(), stdout);
}
