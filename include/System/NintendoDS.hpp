#pragma once

#include <include/ARM/ARM7.hpp>
#include <include/ARM/ARM9.hpp>
#include <include/Memory/MemoryBlock.hpp>
#include <include/Memory/MemoryMap.hpp>
#include <include/Memory/NDS7.hpp>
#include <include/Memory/NDS9.hpp>
#include <include/Types.hpp>

class NintendoDS
{
public:
    NintendoDS();

private:
    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Memory
    ///-----------------------------------------------------------------------------------------------------------------------------
    MemoryBlock<memory::MAIN_RAM_SIZE> mainRam_;
    MemoryBlock<memory::SHARED_WRAM_SIZE> wram_;
    MemoryBlock<memory::VRAM_SIZE> vram_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Buses
    ///-----------------------------------------------------------------------------------------------------------------------------
    memory::NDS7 nds7_;
    memory::NDS9 nds9_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// CPUs
    ///-----------------------------------------------------------------------------------------------------------------------------
    arm::ARM7 arm7_;
    arm::ARM9 arm9_;
};
