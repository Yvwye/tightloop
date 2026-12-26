#pragma once

#include <cstddef>
#include <cstdint>

namespace tl {

class FrameArena {
public:
    explicit FrameArena(std::size_t capacity = 1u << 20)
        : data_(new std::uint8_t[capacity]), capacity_(capacity) {}
    ~FrameArena() { delete[] data_; }

    FrameArena(const FrameArena&) = delete;
    FrameArena& operator=(const FrameArena&) = delete;

    void* Alloc(std::size_t size, std::size_t align = 8) {
        const std::size_t aligned = (offset_ + align - 1) & ~(align - 1);
        if (aligned > capacity_ || size > capacity_ - aligned) return nullptr;
        offset_ = aligned + size;
        return data_ + aligned;
    }

    void Reset() { offset_ = 0; }
    std::size_t Used() const { return offset_; }
    std::size_t Capacity() const { return capacity_; }

private:
    std::uint8_t* data_;
    std::size_t capacity_;
    std::size_t offset_ = 0;
};

} // namespace tl
