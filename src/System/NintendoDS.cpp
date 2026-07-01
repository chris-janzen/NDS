#include <include/System/NintendoDS.hpp>

NintendoDS::NintendoDS() :
    mainRam_(),
    wram_(),
    vram_(),
    nds7_(mainRam_),
    arm7_({&memory::NDS7::ReadMemory, nds7_}, {&memory::NDS7::WriteMemory, nds7_})
{
}
