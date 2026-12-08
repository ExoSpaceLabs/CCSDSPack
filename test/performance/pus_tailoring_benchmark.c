// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
// Hosted Linux profiling only. Exercise the public C11 codecs, with fixed
// independent wire vectors, no C++ facade or allocations in the timed loop.
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ccsdspack/c/ccsdspack.h"

static volatile uint64_t sink;
static const size_t iterations = 1000000U;
static const size_t warmup = 10000U;

static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) exit(2);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static void check(const int valid) {
    if (!valid) {
        fputs("PUS C benchmark vector or status mismatch\n", stderr);
        exit(1);
    }
}

#define MEASURE(NAME, CALL, OBSERVE) do { \
    size_t i; \
    uint64_t start, elapsed; \
    for (i = 0; i < warmup; ++i) { check((CALL) == CCSDS_STATUS_OK); sink += (OBSERVE); } \
    start = now_ns(); \
    for (i = 0; i < iterations; ++i) { check((CALL) == CCSDS_STATUS_OK); sink += (OBSERVE); } \
    elapsed = now_ns() - start; \
    printf("%s,%s,%zu,%.3f\n", label, NAME, iterations, (double)elapsed / (double)iterations); \
} while (0)

int main(int argc, char **argv) {
    const char *label;
    const ccsds_pus_a_tc_tailoring_t atc = {2U, 0U};
    const ccsds_cuc_config_t cuc = {
        CCSDS_CUC_EPOCH_CCSDS_1958_TAI, CCSDS_CUC_PFIELD_EXPLICIT, 4U, 2U
    };
    const ccsds_pus_a_tm_tailoring_t atm = {2U, 1U, 1U, cuc, 0U};
    const ccsds_pus_c_tm_tailoring_t ctm = {1U, cuc, 0U};
    const ccsds_pus_tc_fields_t tc = {
        .acknowledgement_flags = 9U, .service_type = 17U, .service_subtype = 1U,
        .source_id = 0x1234U
    };
    const ccsds_pus_a_tm_fields_t a = {3U, 25U, 7U, 0x1234U, {0x10203040U, 0x4321U}};
    const ccsds_pus_c_tm_fields_t c = {10U, 3U, 25U, 0x2345U, 0x1234U, {0x10203040U, 0x4321U}};
    const uint8_t atc_wire[] = {0x19U, 17U, 1U, 0x12U, 0x34U};
    const uint8_t atm_wire[] = {
        0x10U, 3U, 25U, 7U, 0x12U, 0x34U, 0x1EU, 0x10U, 0x20U, 0x30U, 0x40U, 0x43U, 0x21U
    };
    const uint8_t ctm_wire[] = {
        0x2AU, 3U, 25U, 0x23U, 0x45U, 0x12U, 0x34U, 0x1EU, 0x10U, 0x20U, 0x30U, 0x40U, 0x43U, 0x21U
    };
    ccsds_pus_tc_fields_t tc_out = {0};
    ccsds_pus_a_tm_fields_t a_out = {0};
    ccsds_pus_c_tm_fields_t c_out = {0};
    uint8_t bytes[32] = {0};
    size_t written = 0U;
    if (argc != 2) return 2;
    label = argv[1];
    puts("label,operation,iterations,ns_per_op");

    check(ccsds_pus_a_tc_encode(&tc, &atc, bytes, sizeof(bytes), &written) == CCSDS_STATUS_OK
        && written == sizeof(atc_wire) && memcmp(bytes, atc_wire, written) == 0);
    check(ccsds_pus_a_tc_decode(atc_wire, sizeof(atc_wire), &atc, &tc_out) == CCSDS_STATUS_OK
        && tc_out.source_id == tc.source_id && tc_out.acknowledgement_flags == tc.acknowledgement_flags
        && tc_out.service_type == tc.service_type && tc_out.service_subtype == tc.service_subtype);
    MEASURE("pus_a_tc_encode", ccsds_pus_a_tc_encode(&tc, &atc, bytes, sizeof(bytes), &written), bytes[0]);
    MEASURE("pus_a_tc_decode", ccsds_pus_a_tc_decode(atc_wire, sizeof(atc_wire), &atc, &tc_out), tc_out.source_id);

    check(ccsds_pus_a_tm_encode(&a, &atm, bytes, sizeof(bytes), &written) == CCSDS_STATUS_OK
        && written == sizeof(atm_wire) && memcmp(bytes, atm_wire, written) == 0);
    check(ccsds_pus_a_tm_decode(atm_wire, sizeof(atm_wire), &atm, &a_out) == CCSDS_STATUS_OK
        && a_out.timestamp.coarse == a.timestamp.coarse && a_out.timestamp.fine == a.timestamp.fine
        && a_out.destination_id == a.destination_id && a_out.packet_subcounter == a.packet_subcounter);
    MEASURE("pus_a_tm_encode", ccsds_pus_a_tm_encode(&a, &atm, bytes, sizeof(bytes), &written), bytes[0]);
    MEASURE("pus_a_tm_decode", ccsds_pus_a_tm_decode(atm_wire, sizeof(atm_wire), &atm, &a_out), a_out.timestamp.coarse);

    check(ccsds_pus_c_tm_encode(&c, &ctm, bytes, sizeof(bytes), &written) == CCSDS_STATUS_OK
        && written == sizeof(ctm_wire) && memcmp(bytes, ctm_wire, written) == 0);
    check(ccsds_pus_c_tm_decode(ctm_wire, sizeof(ctm_wire), &ctm, &c_out) == CCSDS_STATUS_OK
        && c_out.timestamp.coarse == c.timestamp.coarse && c_out.timestamp.fine == c.timestamp.fine
        && c_out.destination_id == c.destination_id && c_out.message_type_counter == c.message_type_counter);
    MEASURE("pus_c_tm_encode", ccsds_pus_c_tm_encode(&c, &ctm, bytes, sizeof(bytes), &written), bytes[0]);
    MEASURE("pus_c_tm_decode", ccsds_pus_c_tm_decode(ctm_wire, sizeof(ctm_wire), &ctm, &c_out), c_out.timestamp.coarse);
    return 0;
}
