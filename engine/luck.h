// The luck of every ball. Works in C, C++ and CUDA. Do not change it.
#ifndef LUCK_H
#define LUCK_H
#ifdef __CUDACC__
#define BOTH __host__ __device__
#else
#define BOTH
#endif
typedef unsigned long long u64;
BOTH static inline u64 mix(u64 z) {
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
BOTH static inline u64 match_luck(u64 seed, u64 m) { return mix(seed ^ mix(m)); }             // once for every match
BOTH static inline int ball_luck(u64 luck, int t) { return (int)(mix(luck + (u64)t) % 10000); } // ball t = 0, 1, 2, ... (extras count too)
#endif
