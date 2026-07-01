#include <include/Memory/Bus.hpp>
#include <include/Types.hpp>
#include <span>
#include <stdexcept>

namespace memory
{
void Bus::PopulatePageTable(PageTable& pgTbl, ByteSpan const mem, int const cycles, u32 const baseAddr, u32 const endAddr)
{
    size_t const blockSize = endAddr - baseAddr;

    if ((mem.size() < PAGE_SIZE) || (blockSize % mem.size() != 0))
    {
        throw std::invalid_argument("Invalid memory block attempted to map to page table");
    }

    size_t const mirrorCnt = blockSize / mem.size();
    size_t const pgCnt = mem.size() / PAGE_SIZE;
    size_t pgTblIndex = baseAddr >> PAGE_SHIFT;

    if ((pgTblIndex + (mirrorCnt * pgCnt)) > pgTbl.size())
    {
        throw std::invalid_argument("Invalid address attempted to map to page table");
    }

    for (size_t i = 0; i < mirrorCnt; ++i)
    {
        for (size_t j = 0; j < pgCnt; ++j)
        {
            pgTbl[pgTblIndex++] = {&mem[j * PAGE_SIZE], cycles};
        }
    }
}
}  // namespace memory
