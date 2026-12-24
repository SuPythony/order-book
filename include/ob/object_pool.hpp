#pragma once

#include <cstddef>
#include <array>
#include <cstdint>

namespace ob {

/*
* Pre-allocated pool of objects
* using a free list and generation
* counts to safely maintain handles
*/
template <typename T, std::size_t N>
class ObjectPool {
    static_assert(N < 0xFFFFFFFFu);

public:
    struct Handle {
        std::uint32_t index{0xFFFFFFFF};
        std::uint32_t generation{0};

        bool valid() const noexcept {
            return index != 0xFFFFFFFF;
        }
    };

    ObjectPool() {
        for (std::uint32_t i = 0; i < N; i++) {
            free_list[i] = i;   
        }
    }

    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;
    ObjectPool(ObjectPool&&) = delete;
    ObjectPool& operator=(ObjectPool&&) = delete;

    /*
    * Allocates an object from the pool
    * and returns a handle to it.
    */
    Handle allocate() noexcept {
        if (free_list_head == 0) return Handle{};
        std::uint32_t index = free_list[--free_list_head];
        return Handle{index, ++generations[index]};
    }

    /*
    * Releases an object back to the pool
    * and increments the generation counter
    * to invalidate other existing handles
    * to the same object.
    * Returns if the release was successful or not.
    */
    bool release(Handle handle) {
        if (!handle_valid(handle)) return false;
        data[handle.index] = T{};
        ++generations[handle.index];
        free_list[free_list_head++] = handle.index;
        return true;
    }

    /*
    * Returns a pointer to the object.
    * Returns nullptr if handle is invalid.
    */
    T* deref(Handle handle) noexcept {
        if (!handle_valid(handle)) return nullptr;
        return &data[handle.index];
    }

    const T* deref(Handle handle) const noexcept {
        if (!handle_valid(handle)) return nullptr;
        return &data[handle.index];
    }

private:
    std::array<T, N> data{};
    std::array<std::uint32_t, N> generations{};
    std::array<std::uint32_t, N> free_list;
    std::uint32_t free_list_head{N};

    bool handle_valid(const Handle& handle) const noexcept {
        return handle.index < N 
            &&  (generations[handle.index] & 1u) // a handle points to a valid live object 
                                                 // only when its generation is odd
            && handle.generation == generations[handle.index];
    }
};
    
}