#pragma once
#include <cstdint>

// Deterministic generator (splitmix64): same seed, same game on PC and 3DS.
class Rng {
public:
    explicit Rng(uint64_t seed) : state_(seed) {}

    uint32_t next() {
        uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return static_cast<uint32_t>((z ^ (z >> 31)) >> 32);
    }

    // Uniform integer in [0, n), n > 0.
    uint32_t below(uint32_t n) {
        const uint32_t reject = (0u - n) % n;
        uint32_t v;
        do v = next(); while (v < reject);
        return v % n;
    }

    bool percent(int p) { return static_cast<int>(below(100)) < p; }

private:
    uint64_t state_;
};
