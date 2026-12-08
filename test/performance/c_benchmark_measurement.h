// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_TEST_C_BENCHMARK_MEASUREMENT_H
#define CCSDSPACK_TEST_C_BENCHMARK_MEASUREMENT_H
/* Hosted direct-C benchmarks only. Include after _POSIX_C_SOURCE. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static inline uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) exit(2);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static inline void benchmark_check(const int valid, const char *message) {
    if (!valid) {
        fputs(message, stderr);
        exit(1);
    }
}

static inline void benchmark_report(const char *label, const char *operation,
                                    size_t iterations, uint64_t elapsed) {
    printf("%s,%s,%zu,%.3f\n", label, operation, iterations,
           (double)elapsed / (double)iterations);
}
#endif
