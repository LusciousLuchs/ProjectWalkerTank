#pragma once
#include <cstdint>
// Small deterministic random generator (xorshift): the same seed always plays the same, on every machine.
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 1) : s(seed * 2654435761u + 88172645463325252ull) { next(); next(); }
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    float uni() { return (next() >> 11) * (1.0f / 9007199254740992.0f); }            // [0,1)
    float range(float a, float b) { return a + (b - a) * uni(); }
    int   irange(int a, int b) { return a + int(uni() * (b - a + 1)) % (b - a + 1); }  // inclusive
    float gauss() { float u = uni() + uni() + uni() + uni() - 2.0f; return u * 1.2247f; }
    bool  chance(float p) { return uni() < p; }
};
