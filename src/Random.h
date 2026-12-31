#pragma once
#include <stdint.h>

inline uint64_t hashValue(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

inline uint64_t randomHash(uint64_t seed, uint64_t day,
                    uint64_t cell, uint64_t stream) {
    uint64_t x = hashValue(seed);
    x ^= hashValue(day + 0x123456789ULL);
    x ^= hashValue(cell + 0xabcdef123ULL);
    x ^= hashValue(stream + 0x987654321ULL);
    return hashValue(x);
}

inline double random01(uint64_t seed, uint64_t day,
                uint64_t cell, uint64_t stream) {
    return static_cast<double>(randomHash(seed, day, cell, stream) >> 11) *
           (1.0 / 9007199254740992.0);
}
