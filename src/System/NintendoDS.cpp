#include <include/System/NintendoDS.hpp>
#include <include/Memory/Bus.hpp>
#include <include/Memory/NDS7.hpp>

NintendoDS::NintendoDS() :
    mainRam_(),
    wram_(),
    vram_(),
    nds7_(mainRam_),
    nds9_(mainRam_),
    arm7_({&memory::Bus::ReadMemory, nds7_}, {&memory::Bus::WriteMemory, nds7_}),
    arm9_({&memory::Bus::ReadMemory, nds9_}, {&memory::Bus::WriteMemory, nds9_})
{
}
