#pragma once

#include <include/Types.hpp>

namespace memory
{
constexpr size_t MAIN_RAM_SIZE = 4 * MiB;
constexpr size_t SHARED_WRAM_SIZE = 32 * KiB;
constexpr size_t TCM_CACHE_SIZE = 60 * KiB;
constexpr size_t VRAM_SIZE = 656 * KiB;
constexpr size_t OAM_PAL_SIZE = 4 * KiB;
constexpr size_t INTERNAL_3D_MEMORY_SIZE = 248 * KiB;
constexpr size_t WIFI_RAM = 8 * KiB;
constexpr size_t FIRMWARE_FLASH_SIZE = 256 * KiB;

namespace nds7
{
constexpr u32 MAIN_RAM_BASE_ADDRESS = 0x0200'0000;
constexpr u32 MAIN_RAM_END_ADDRESS = 0x0300'0000;

constexpr size_t BIOS_SIZE = 16 * KiB;
constexpr size_t WRAM_SIZE = 64 * KiB;
}  // namespace nds7

namespace nds9
{
constexpr size_t ITCM_SIZE = 32 * KiB;
constexpr size_t DTCM_SIZE = 16 * KiB;
}  // namespace nds9
}  // namespace memory
