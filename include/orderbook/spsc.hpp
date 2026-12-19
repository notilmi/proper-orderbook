#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace ilmi::engine
{
    inline constexpr std::size_t kCacheLineSize = 64;

    /// Lock-free Single-Producer Single-Consumer (SPSC) bounded ring buffer.
    template <typename T, std::size_t Capacity>
    requires (Capacity >= 2 && (Capacity & (Capacity - 1)) == 0 && std::is_trivially_copyable_v<T>)
    class SpscRingBuffer
    {
    public:
        SpscRingBuffer() = default;
        ~SpscRingBuffer() = default;

        SpscRingBuffer(const SpscRingBuffer&) = delete;
        auto operator=(const SpscRingBuffer&) -> SpscRingBuffer& = delete;
        SpscRingBuffer(SpscRingBuffer&&) = delete;
        auto operator=(SpscRingBuffer&&) -> SpscRingBuffer& = delete;

        /// Producer-only: push an item if space is available. Returns false if full.
        [[nodiscard]] auto try_push(const T& item) noexcept -> bool
        {
            const auto head = head_.load(std::memory_order_relaxed);
            const auto next_head = (head + 1) & kMask;

            if (next_head == tail_.load(std::memory_order_acquire))
            {
                return false;
            }

            buffer_[head] = item;
            head_.store(next_head, std::memory_order_release);
            return true;
        }

        /// Consumer-only: pop the oldest item into `out`. Returns false if empty.
        [[nodiscard]] auto try_pop(T& out) noexcept -> bool
        {
            const auto tail = tail_.load(std::memory_order_relaxed);

            if (tail == head_.load(std::memory_order_acquire))
            {
                return false;
            }

            out = buffer_[tail];
            tail_.store((tail + 1) & kMask, std::memory_order_release);
            return true;
        }

        [[nodiscard]] auto empty() const noexcept -> bool
        {
            return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
        }

        [[nodiscard]] auto full() const noexcept -> bool
        {
            const auto next_head = (head_.load(std::memory_order_acquire) + 1) & kMask;
            return next_head == tail_.load(std::memory_order_acquire);
        }

        [[nodiscard]] auto size() const noexcept -> std::size_t
        {
            const auto head = head_.load(std::memory_order_acquire);
            const auto tail = tail_.load(std::memory_order_acquire);
            return (head - tail) & kMask;
        }

        [[nodiscard]] static constexpr auto capacity() noexcept -> std::size_t
        {
            return Capacity - 1;
        }

    private:
        static constexpr std::size_t kMask = Capacity - 1;

        alignas(kCacheLineSize) std::atomic<std::size_t> head_{0};
        alignas(kCacheLineSize) std::atomic<std::size_t> tail_{0};
        alignas(kCacheLineSize) std::array<T, Capacity> buffer_{};
    };
}
