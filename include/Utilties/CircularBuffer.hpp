#pragma once

#include <include/Types.hpp>
#include <array>

template<typename T, size_t len>
class CircularBuffer
{
public:
    CircularBuffer() noexcept;

    void Clear() noexcept;

    bool Full() const noexcept;
    bool Empty() const noexcept;
    size_t Size() const noexcept;

    void Push(T val);
    T Pop();

    T const& PeakTail() const;
    T const& PeakHead() const;

private:
    std::array<T, len> buffer_;
    size_t head_;
    size_t tail_;
    size_t count_;
};

#include <include/Utilties/CircularBuffer.tpp>
