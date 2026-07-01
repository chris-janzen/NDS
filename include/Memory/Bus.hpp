#pragma once

#include <include/ARM/ArmTypes.hpp>
#include <include/Types.hpp>
#include <utility>
#include <vector>

namespace memory
{
class Bus
{
public:
    virtual ~Bus() = default;

    virtual std::pair<u32, int> ReadMemory(u32 address, arm::DataSize length) = 0;
    virtual int WriteMemory(u32 address, u32 value, arm::DataSize length) = 0;

protected:
    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Page tables
    ///-----------------------------------------------------------------------------------------------------------------------------
    static constexpr size_t PAGE_SIZE = 16 * KiB;
    static constexpr size_t BLOCK_SIZE = 16 * MiB;
    static constexpr size_t BLOCK_COUNT = 11;
    static constexpr size_t PAGE_TABLE_SIZE = (BLOCK_SIZE * BLOCK_COUNT) / PAGE_SIZE;

    static constexpr u32 PAGE_OFFSET_MASK = PAGE_SIZE - 1;
    static constexpr u32 PAGE_SHIFT = std::popcount(PAGE_OFFSET_MASK);

    struct PageTableEntry
    {
        std::byte* ptr;
        int cycles;
    };

    using PageTable = std::vector<PageTableEntry>;

    PageTable readPageTable_;
    PageTable writePageTable_;

    void PopulatePageTable(PageTable& pgTbl, ByteSpan mem, int cycles, u32 baseAddr, u32 endAddr);
};
}  // namespace memory
