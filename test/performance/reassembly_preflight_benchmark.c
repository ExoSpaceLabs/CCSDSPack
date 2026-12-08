// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ccsdspack/c/ccsdspack.h"

static volatile uint64_t sink;
static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) exit(2);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}
static void check(int ok) {
    if (!ok) {
        fputs("reassembly benchmark mismatch\n", stderr);
        exit(1);
    }
}
static void measure(const char *label, int validate, size_t count) {
    const size_t iterations = 1000000U;
    uint8_t data[256], output[256];
    ccsds_primary_header_t header = {0U, 0U, 0U, 42U, 3U, 16383U, 0U};
    ccsds_reassembly_state_t state;
    size_t written = 0U, i;
    int complete = 0;
    uint64_t start = 0U;
    memset(data, 0xA5, sizeof(data));
    ccsds_reassembly_reset(&state, validate);
    check(ccsds_reassembly_accept(&state, &header,
        (ccsds_buffer_view_t){data, count}, output, sizeof(output), &written, &complete)
        == CCSDS_STATUS_OK);
    check(written == count && complete == 1 && memcmp(data, output, count) == 0);
    for (i = 0U; i < iterations + 10000U; ++i) {
        if (i == 10000U) start = now_ns();
        ccsds_reassembly_reset(&state, validate);
        check(ccsds_reassembly_accept(&state, &header,
            (ccsds_buffer_view_t){data, count}, output, sizeof(output), &written, &complete)
            == CCSDS_STATUS_OK);
        sink += written + (unsigned)complete + output[0];
    }
    printf("%s,reassembly_%s_%zu,%zu,%.3f\n", label,
        validate ? "checked" : "unchecked", count, iterations,
        (double)(now_ns() - start) / (double)iterations);
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    puts("label,operation,iterations,ns_per_op");
    measure(argv[1], 1, 1U);
    measure(argv[1], 1, 256U);
    measure(argv[1], 0, 1U);
    measure(argv[1], 0, 256U);
    return 0;
}
