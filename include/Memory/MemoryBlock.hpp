#pragma once

#include <include/Types.hpp>
#include <cstring>
#include <memory>

template<size_t len>
class MemoryBlock
{
    static_assert(len > 0, "Can't create empty MemBlock");

public:
    MemoryBlock(MemoryBlock const&) = delete;
    MemoryBlock& operator=(MemoryBlock const&) = delete;
    MemoryBlock(MemoryBlock&&) = delete;
    MemoryBlock& operator=(MemoryBlock&&) = delete;

    MemoryBlock();

    constexpr size_t size() const noexcept;

    std::byte& at(size_t index);
    std::byte const& at(size_t index) const;

    std::byte& operator[](size_t index);
    std::byte const& operator[](size_t index) const;

    std::byte* data();
    const std::byte* data() const;

    std::byte* begin();
    std::byte* end();

private:
    std::unique_ptr<std::byte[]> memory_;
};

#include <include/Memory/MemoryBlock.tpp>
