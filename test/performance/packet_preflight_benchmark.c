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
        fputs("packet preflight benchmark wire/status mismatch\n", stderr);
        exit(1);
    }
}
static void measure(const char *label, int finalize, int crc_enabled) {
    const size_t iterations = 1000000U;
    const uint8_t first[] = {0xAAU}, second[] = {0x55U};
    const uint8_t no_crc[] = {0, 0, 0xC0, 0, 0, 1, 0xAA, 0x55};
    const uint8_t with_crc[] = {0, 0, 0xC0, 0, 0, 3, 0xAA, 0x55, 0x2E, 0xBB};
    const uint8_t *expected = crc_enabled ? with_crc : no_crc;
    const size_t expected_size = crc_enabled ? sizeof(with_crc) : sizeof(no_crc);
    const ccsds_packet_error_control_t mode = crc_enabled
        ? CCSDS_PACKET_ERROR_CONTROL_CRC16 : CCSDS_PACKET_ERROR_CONTROL_NONE;
    const ccsds_packet_data_parts_t parts = {{first, 1U}, {second, 1U}};
    ccsds_primary_header_t header = {0U, 0U, 0U, 0U, 3U, 0U, 0U};
    uint16_t crc = 0U;
    size_t size = 0U, written = 0U, i;
    uint8_t output[sizeof(with_crc)];
    uint64_t start = 0U;
    check(ccsds_packet_finalize_parts(&header, 0U, parts, mode, NULL, &crc, &size)
          == CCSDS_STATUS_OK);
    check(size == expected_size && crc == (crc_enabled ? 0x2EBBU : 0U));
    check(ccsds_packet_encode_parts(&header, parts, mode, crc, output,
          sizeof(output), &written) == CCSDS_STATUS_OK);
    check(written == expected_size && memcmp(output, expected, written) == 0);
    for (i = 0U; i < iterations + 10000U; ++i) {
        if (i == 10000U) start = now_ns();
        if (finalize) {
            check(ccsds_packet_finalize_parts(&header, 0U, parts, mode,
                  NULL, &crc, &size) == CCSDS_STATUS_OK);
            sink += crc + size;
        } else {
            check(ccsds_packet_encode_parts(&header, parts, mode, crc,
                  output, sizeof(output), &written) == CCSDS_STATUS_OK);
            sink += output[written - 1U];
        }
    }
    printf("%s,%s_%s,%zu,%.3f\n", label, finalize ? "finalize" : "encode",
           crc_enabled ? "crc16" : "none", iterations,
           (double)(now_ns() - start) / (double)iterations);
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    puts("label,operation,iterations,ns_per_op");
    measure(argv[1], 1, 0);
    measure(argv[1], 1, 1);
    measure(argv[1], 0, 0);
    measure(argv[1], 0, 1);
    return 0;
}
