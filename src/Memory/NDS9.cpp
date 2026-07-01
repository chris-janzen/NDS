#include <include/ARM/ArmTypes.hpp>
#include <include/Memory/NDS9.hpp>
#include <include/Types.hpp>
#include <utility>

namespace memory
{
NDS9::NDS9(ByteSpan mainRam) : mainRam_(mainRam)
{
}

std::pair<u32, int> NDS9::ReadMemory(u32 const address, arm::DataSize const length)
{
    (void)address;
    (void)length;
    return {0, 0};
}

int NDS9::WriteMemory(u32 const address, u32 const value, arm::DataSize const length)
{
    (void)address;
    (void)value;
    (void)length;
    return 0;
}
}
