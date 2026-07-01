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
class NDS9 : public Bus
{
public:
    NDS9(ByteSpan mainRam);

    std::pair<u32, int> ReadMemory(u32 address, arm::DataSize length) override;
    int WriteMemory(u32 address, u32 value, arm::DataSize length) override;

private:
    ///-----------------------------------------------------------------------------------------------------------------------------
    /// NDS9 Exclusive Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    MemoryBlock<nds9::ITCM_SIZE> itcm_;
    MemoryBlock<nds9::DTCM_SIZE> dtcm_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Shared Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    ByteSpan mainRam_;
    ByteSpan sharedWram_;
};
}  // namespace memory