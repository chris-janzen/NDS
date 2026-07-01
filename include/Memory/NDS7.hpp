#pragma once

#include <include/ARM/ArmTypes.hpp>
#include <include/Memory/MemoryBlock.hpp>
#include <include/Types.hpp>
#include <include/Memory/MemoryMap.hpp>
#include <array>
#include <span>
#include <utility>
#include <vector>

namespace memory
{
class NDS7
{
public:
    NDS7(std::span<std::byte> mainRam);

    std::pair<u32, int> ReadMemory(u32 address, arm::DataSize length);
    int WriteMemory(u32 address, u32 value, arm::DataSize length);

private:
    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Page tables
    ///-----------------------------------------------------------------------------------------------------------------------------
    static constexpr size_t PAGE_SIZE = 16 * KiB;
    static constexpr size_t BLOCK_SIZE = 16 * MiB;
    static constexpr size_t BLOCK_COUNT = 11;
    static constexpr size_t PAGE_TABLE_SIZE = (BLOCK_SIZE * BLOCK_COUNT) / PAGE_SIZE;

    static constexpr u32 PAGE_OFFSET_MASK = PAGE_SIZE - 1;
    static constexpr u32 PAGE_SHIFT = std::popcount(PAGE_OFFSET_MASK);

    // using PageTable = std::array<std::byte*, PAGE_TABLE_SIZE>;
    struct PageTableEntry
    {
        std::byte* ptr;
        int cycles;
    };

    using PageTable = std::vector<PageTableEntry>;

    PageTable readPageTable_;
    PageTable writePageTable_;

    void PopulatePageTable(PageTable& pgTbl, std::span<std::byte> mem, int cycles, u32 baseAddr, u32 endAddr);

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// NDS7 Exclusive Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    MemoryBlock<memory::nds7::BIOS_SIZE> bios_;
    MemoryBlock<memory::nds7::WRAM_SIZE> wram_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Shared Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    std::span<std::byte> mainRam_;
    std::span<std::byte> sharedWram_;
    std::span<std::byte> vramC_;
    std::span<std::byte> vramD_;
};
}
