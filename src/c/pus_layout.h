// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_INTERNAL_PUS_LAYOUT_H
#define CCSDSPACK_INTERNAL_PUS_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

/* Structural sizes only: no pointer access or claim of valid tailoring.
 * Internal to C11 codecs and C++ compatibility adapters. Checked public
 * sizing and encode/decode entry points retain their validation contracts.
 * Identifier/spare widths are octet-valued; timestamp_octets is the
 * C11 CUC structural size (or zero when disabled).
 */
static inline size_t ccsds_internal_pus_tc_size(
    const uint8_t identifier_octets, const uint8_t spare_octets) {
    return (size_t)3U + identifier_octets + spare_octets;
}

static inline size_t ccsds_internal_pus_tm_tail_size(
    const uint8_t identifier_octets, const size_t timestamp_octets,
    const uint8_t spare_octets) {
    return (size_t)identifier_octets + timestamp_octets + spare_octets;
}

static inline size_t ccsds_internal_pus_a_tm_size(
    const uint8_t subcounter_present, const size_t tail_octets) {
    return (size_t)3U + (subcounter_present != 0U ? 1U : 0U) + tail_octets;
}

static inline size_t ccsds_internal_pus_c_tm_size(const size_t tail_octets) {
    return (size_t)5U + tail_octets;
}
#endif
