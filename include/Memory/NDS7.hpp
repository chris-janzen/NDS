#pragma once

#include <include/ARM/ArmTypes.hpp>
#include <include/Memory/Bus.hpp>
#include <include/Memory/MemoryBlock.hpp>
#include <include/Memory/MemoryMap.hpp>
#include <include/Types.hpp>
#include <array>
#include <span>
#include <utility>
#include <vector>

namespace memory
{
class NDS7 : public Bus
{
public:
    NDS7(ByteSpan mainRam);

    std::pair<u32, int> ReadMemory(u32 address, arm::DataSize length) override;
    int WriteMemory(u32 address, u32 value, arm::DataSize length) override;

private:
    ///-----------------------------------------------------------------------------------------------------------------------------
    /// NDS7 Exclusive Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    MemoryBlock<memory::nds7::BIOS_SIZE> bios_;
    MemoryBlock<memory::nds7::WRAM_SIZE> wram_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Shared Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    ByteSpan mainRam_;
    ByteSpan sharedWram_;
    ByteSpan vramC_;
    ByteSpan vramD_;
};
}
