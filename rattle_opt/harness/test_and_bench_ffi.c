#define _POSIX_C_SOURCE 200809L
#include "../include/rand_xoshiro_rattle.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static inline uint64_t rotl64(uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

static inline uint32_t rotl32(uint32_t x, int k) {
    return (x << k) | (x >> (32 - k));
}

static inline uint64_t ref_x256_next(uint64_t s[4]) {
    const uint64_t result = rotl64(s[0] + s[3], 23) + s[0];
    const uint64_t t = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl64(s[3], 45);
    return result;
}

static inline uint32_t ref_x128_next(uint32_t s[4]) {
    const uint32_t result = rotl32(s[0] + s[3], 7) + s[0];
    const uint32_t t = s[1] << 9;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl32(s[3], 11);
    return result;
}

static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

static int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

static void verify_parity(void) {
    const uint64_t seeds256[][4] = {
        {1, 2, 3, 4},
        {0x0123456789abcdefULL, 0xfedcba9876543210ULL, 0xdeadbeefcafebabeULL, 0x1337c0defaceb00cULL},
        {0, 0, 0, 0},
        {UINT64_MAX, 1ULL << 63, 0xaaaaaaaaaaaaaaaaULL, 0x5555555555555555ULL},
    };
    const uint32_t seeds128[][4] = {
        {1, 2, 3, 4},
        {0x01234567U, 0x89abcdefU, 0xdeadbeefU, 0xcafebabeU},
        {0, 0, 0, 0},
        {UINT32_MAX, 1U << 31, 0xaaaaaaaaU, 0x55555555U},
    };
    const size_t lens[] = {0, 1, 7, 128, 511, 512, 1024, 2047, 2048, 2049, 4096, 8192, 16384};
    const size_t max_len = 16384;

    uint64_t *ref64 = (uint64_t *)malloc(max_len * sizeof(uint64_t));
    uint64_t *base64 = (uint64_t *)malloc(max_len * sizeof(uint64_t));
    uint64_t *opt64 = (uint64_t *)malloc(max_len * sizeof(uint64_t));
    uint32_t *ref32 = (uint32_t *)malloc(max_len * sizeof(uint32_t));
    uint32_t *base32 = (uint32_t *)malloc(max_len * sizeof(uint32_t));
    uint32_t *opt32 = (uint32_t *)malloc(max_len * sizeof(uint32_t));
    if (!ref64 || !base64 || !opt64 || !ref32 || !base32 || !opt32) {
        fprintf(stderr, "allocation failed\n");
        exit(1);
    }

    for (size_t si = 0; si < sizeof(seeds256) / sizeof(seeds256[0]); si++) {
        for (size_t li = 0; li < sizeof(lens) / sizeof(lens[0]); li++) {
            size_t n = lens[li];
            uint64_t st_ref[4], st_base[4], st_opt[4];
            memcpy(st_ref, seeds256[si], sizeof(st_ref));
            memcpy(st_base, seeds256[si], sizeof(st_base));
            memcpy(st_opt, seeds256[si], sizeof(st_opt));

            for (size_t i = 0; i < n; i++) ref64[i] = ref_x256_next(st_ref);
            rand_xoshiro256pp_fill_u64_base_ffi(st_base, 4, base64, n);
            rand_xoshiro256pp_fill_u64_opt_ffi(st_opt, 4, opt64, n);

            if (n > 0 && memcmp(ref64, base64, n * sizeof(uint64_t)) != 0) {
                fprintf(stderr, "FAIL x256 base output mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
            if (n > 0 && memcmp(ref64, opt64, n * sizeof(uint64_t)) != 0) {
                fprintf(stderr, "FAIL x256 opt output mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
            if (memcmp(st_ref, st_base, sizeof(st_ref)) != 0) {
                fprintf(stderr, "FAIL x256 base state mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
            if (memcmp(st_ref, st_opt, sizeof(st_ref)) != 0) {
                fprintf(stderr, "FAIL x256 opt state mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
        }
    }

    for (size_t si = 0; si < sizeof(seeds128) / sizeof(seeds128[0]); si++) {
        for (size_t li = 0; li < sizeof(lens) / sizeof(lens[0]); li++) {
            size_t n = lens[li];
            uint32_t st_ref[4], st_base[4], st_opt[4];
            memcpy(st_ref, seeds128[si], sizeof(st_ref));
            memcpy(st_base, seeds128[si], sizeof(st_base));
            memcpy(st_opt, seeds128[si], sizeof(st_opt));

            for (size_t i = 0; i < n; i++) ref32[i] = ref_x128_next(st_ref);
            rand_xoshiro128pp_fill_u32_base_ffi(st_base, 4, base32, n);
            rand_xoshiro128pp_fill_u32_opt_ffi(st_opt, 4, opt32, n);

            if (n > 0 && memcmp(ref32, base32, n * sizeof(uint32_t)) != 0) {
                fprintf(stderr, "FAIL x128 base output mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
            if (n > 0 && memcmp(ref32, opt32, n * sizeof(uint32_t)) != 0) {
                fprintf(stderr, "FAIL x128 opt output mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
            if (memcmp(st_ref, st_base, sizeof(st_ref)) != 0) {
                fprintf(stderr, "FAIL x128 base state mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
            if (memcmp(st_ref, st_opt, sizeof(st_ref)) != 0) {
                fprintf(stderr, "FAIL x128 opt state mismatch seed=%zu len=%zu\n", si, n);
                exit(1);
            }
        }
    }

    printf("PARITY_OK: xoshiro256pp & xoshiro128pp base/opt FFI match reference bit-for-bit across all %zu seeds x %zu lengths\n",
           sizeof(seeds256) / sizeof(seeds256[0]), sizeof(lens) / sizeof(lens[0]));

    free(ref64);
    free(base64);
    free(opt64);
    free(ref32);
    free(base32);
    free(opt32);
}

static void bench_ffi(void) {
    const size_t byte_sizes[] = {1024, 4096, 8192, 16384, 32768, 65536};
    const int rounds = 25;
    uint64_t *buf64 = (uint64_t *)aligned_alloc(64, 65536);
    uint32_t *buf32 = (uint32_t *)aligned_alloc(64, 65536);
    volatile uint64_t sink = 0;

    printf("\n=== Rattle FFI Benchmarks (median of %d rounds, ns/call) ===\n", rounds);
    printf("%-10s %-12s %12s %12s %10s\n", "PRNG", "Size", "rattle-base", "rattle-opt", "speedup");

    for (size_t i = 0; i < sizeof(byte_sizes) / sizeof(byte_sizes[0]); i++) {
        size_t bytes = byte_sizes[i];
        size_t n64 = bytes / 8;
        int iters = (bytes <= 4096) ? 4096 : (bytes <= 16384 ? 1024 : 512);
        double t_base[25], t_opt[25];

        uint64_t st[4] = {1, 2, 3, 4};
        for (int w = 0; w < 64; w++) {
            rand_xoshiro256pp_fill_u64_base_ffi(st, 4, buf64, n64);
            rand_xoshiro256pp_fill_u64_opt_ffi(st, 4, buf64, n64);
        }
        for (int r = 0; r < rounds; r++) {
            double t0 = now_ns();
            for (int k = 0; k < iters; k++) {
                rand_xoshiro256pp_fill_u64_base_ffi(st, 4, buf64, n64);
                sink ^= buf64[0];
            }
            t_base[r] = (now_ns() - t0) / iters;

            double t1 = now_ns();
            for (int k = 0; k < iters; k++) {
                rand_xoshiro256pp_fill_u64_opt_ffi(st, 4, buf64, n64);
                sink ^= buf64[0];
            }
            t_opt[r] = (now_ns() - t1) / iters;
        }
        qsort(t_base, rounds, sizeof(double), cmp_double);
        qsort(t_opt, rounds, sizeof(double), cmp_double);
        double mb = t_base[rounds / 2];
        double mo = t_opt[rounds / 2];
        printf("%-10s %7zu B    %9.1f ns %9.1f ns %9.2fx\n", "xoshiro256", bytes, mb, mo, mb / mo);
    }

    for (size_t i = 0; i < sizeof(byte_sizes) / sizeof(byte_sizes[0]); i++) {
        size_t bytes = byte_sizes[i];
        size_t n32 = bytes / 4;
        int iters = (bytes <= 4096) ? 4096 : (bytes <= 16384 ? 1024 : 512);
        double t_base[25], t_opt[25];

        uint32_t st[4] = {1, 2, 3, 4};
        for (int w = 0; w < 64; w++) {
            rand_xoshiro128pp_fill_u32_base_ffi(st, 4, buf32, n32);
            rand_xoshiro128pp_fill_u32_opt_ffi(st, 4, buf32, n32);
        }
        for (int r = 0; r < rounds; r++) {
            double t0 = now_ns();
            for (int k = 0; k < iters; k++) {
                rand_xoshiro128pp_fill_u32_base_ffi(st, 4, buf32, n32);
                sink ^= buf32[0];
            }
            t_base[r] = (now_ns() - t0) / iters;

            double t1 = now_ns();
            for (int k = 0; k < iters; k++) {
                rand_xoshiro128pp_fill_u32_opt_ffi(st, 4, buf32, n32);
                sink ^= buf32[0];
            }
            t_opt[r] = (now_ns() - t1) / iters;
        }
        qsort(t_base, rounds, sizeof(double), cmp_double);
        qsort(t_opt, rounds, sizeof(double), cmp_double);
        double mb = t_base[rounds / 2];
        double mo = t_opt[rounds / 2];
        printf("%-10s %7zu B    %9.1f ns %9.1f ns %9.2fx\n", "xoshiro128", bytes, mb, mo, mb / mo);
    }
    (void)sink;
    free(buf64);
    free(buf32);
}

int main(void) {
    verify_parity();
    bench_ffi();
    return 0;
}
