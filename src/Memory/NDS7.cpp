#include <include/ARM/ArmTypes.hpp>
#include <include/Memory/NDS7.hpp>
#include <include/Types.hpp>
#include <include/Utilties/Helpers.hpp>
#include <span>
#include <stdexcept>
#include <utility>

namespace memory
{
NDS7::NDS7(ByteSpan const mainRam)
{
    readPageTable_.resize(PAGE_TABLE_SIZE, {nullptr, 0});
    writePageTable_.resize(PAGE_TABLE_SIZE, {nullptr, 0});

    readPageTable_[0] = {bios_.data(), 1};
    PopulatePageTable(readPageTable_, mainRam, 1, nds7::MAIN_RAM_BASE_ADDRESS, nds7::MAIN_RAM_END_ADDRESS);
    PopulatePageTable(writePageTable_, mainRam, 1, nds7::MAIN_RAM_BASE_ADDRESS, nds7::MAIN_RAM_END_ADDRESS);
}

std::pair<u32, int> NDS7::ReadMemory(u32 const address, arm::DataSize const length)
{
    size_t const page = address >> PAGE_SHIFT;
    auto const pgTblEntry = readPageTable_[page];

    if (pgTblEntry.ptr)
    {
        size_t const pageOffset = address & PAGE_OFFSET_MASK;

        switch (length)
        {
            case arm::DataSize::BYTE:
                return {static_cast<u8>(pgTblEntry.ptr[pageOffset]), pgTblEntry.cycles};
            case arm::DataSize::HALFWORD:
                return {MemCpyInit<u16>(pgTblEntry.ptr + pageOffset), pgTblEntry.cycles};
            case arm::DataSize::WORD:
                return {MemCpyInit<u32>(pgTblEntry.ptr + pageOffset), pgTblEntry.cycles};
        }
    }

    return {0, 0};
}

int NDS7::WriteMemory(u32 const address, u32 const value, arm::DataSize const length)
{
    size_t const page = address >> PAGE_SHIFT;
    auto const pgTblEntry = readPageTable_[page];

    if (pgTblEntry.ptr)
    {
        size_t const pageOffset = address & PAGE_OFFSET_MASK;

        switch (length)
        {
            case arm::DataSize::BYTE:
                pgTblEntry.ptr[pageOffset] = static_cast<std::byte>(value);
                break;
            case arm::DataSize::HALFWORD:
                std::memcpy(pgTblEntry.ptr + pageOffset, &value, static_cast<size_t>(arm::DataSize::HALFWORD));
                break;
            case arm::DataSize::WORD:
                std::memcpy(pgTblEntry.ptr + pageOffset, &value, static_cast<size_t>(arm::DataSize::WORD));
                break;
        }

        return pgTblEntry.cycles;
    }

    return 0;
}
}  // namespace memory
