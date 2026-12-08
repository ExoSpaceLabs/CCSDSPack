// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_INTERNAL_PUS_SPARE_H
#define CCSDSPACK_INTERNAL_PUS_SPARE_H
#include <stddef.h>
#include <stdint.h>

/* Internal helper: caller has checked the complete output capacity.
 * Keep the same bounded zero-fill loop, including zero spare octets.
 */
static inline void ccsds_internal_pus_write_spare(
    uint8_t *output, const size_t offset, const uint8_t spare_octets) {
    uint8_t index;
    for (index = 0U; index < spare_octets; ++index) {
        output[offset + (size_t)index] = 0U;
    }
}
#endif
