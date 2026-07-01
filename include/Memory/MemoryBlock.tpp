#pragma once

#include <include/Memory/MemoryBlock.hpp>
#include <cstring>
#include <memory>
#include <stdexcept>

template<size_t len>
MemoryBlock<len>::MemoryBlock()
{
    memory_ = std::make_unique<std::byte[]>(len);
    std::memset(memory_.get(), 0, len);
}

template<size_t len>
constexpr size_t MemoryBlock<len>::size() const noexcept
{
    return len;
}

template<size_t len>
std::byte& MemoryBlock<len>::at(size_t const index)
{
    if (index >= size())
    {
        throw std::out_of_range("MemoryBlock access out of range");
    }

    return memory_[index];
}

template<size_t len>
std::byte const& MemoryBlock<len>::at(size_t const index) const
{
    if (index >= size())
    {
        throw std::out_of_range("MemoryBlock access out of range");
    }

    return memory_[index];
}

template<size_t len>
std::byte& MemoryBlock<len>::operator[](size_t const index)
{
    return memory_[index];
}

template<size_t len>
std::byte const& MemoryBlock<len>::operator[](size_t const index) const
{
    return memory_[index];
}

template<size_t len>
std::byte* MemoryBlock<len>::data()
{
    return memory_.get();
}

template<size_t len>
const std::byte* MemoryBlock<len>::data() const
{
    return memory_.get();
}

template<size_t len>
std::byte* MemoryBlock<len>::begin()
{
    return data();
}

template<size_t len>
std::byte* MemoryBlock<len>::end()
{
    return begin() + size();
}
