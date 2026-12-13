#pragma once

#include <bit>
#include <cassert>
#include <concepts>
#include <cstdint>

namespace tysiac {

/// PCG32 (pcg-random.org). Each stream id gives an independent sequence for the same seed.
class Rng {
  public:
    constexpr explicit Rng(std::uint64_t seed, std::uint64_t stream = 0) : increment_((stream << 1) | 1) {
        next();
        state_ += seed;
        next();
    }

    constexpr std::uint32_t next() {
        std::uint64_t old = state_;
        state_ = old * std::uint64_t{6364136223846793005u} + increment_;
        auto xorshifted = static_cast<std::uint32_t>(((old >> 18) ^ old) >> 27);
        auto rotation = static_cast<int>(old >> 59);
        return std::rotr(xorshifted, rotation);
    }

    /// Uniform in [0, bound). Lemire's method on 32 bits so no 128-bit multiply is needed.
    constexpr int below(std::integral auto bound) {
        assert(bound > 0 && static_cast<std::uint64_t>(bound) <= INT32_MAX);
        auto range = static_cast<std::uint32_t>(bound);
        std::uint64_t product = std::uint64_t{next()} * range;
        auto low = static_cast<std::uint32_t>(product);
        if (low < range) {
            std::uint32_t threshold = (0u - range) % range;
            while (low < threshold) {
                product = std::uint64_t{next()} * range;
                low = static_cast<std::uint32_t>(product);
            }
        }
        return static_cast<int>(product >> 32);
    }

  private:
    std::uint64_t state_ = 0;
    std::uint64_t increment_;
};

} // namespace tysiac
