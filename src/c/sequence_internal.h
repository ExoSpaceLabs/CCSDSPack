// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_INTERNAL_SEQUENCE_H
#define CCSDSPACK_INTERNAL_SEQUENCE_H
#include "ccsdspack/c/validation.h"

/* Internal state transition only. The caller must have validated the
 * non-null primary header and destination state before invoking this.
 * Sequence acceptance policy is deliberately separate from this update.
 */
static inline void ccsds_internal_sequence_commit_validated(
    ccsds_sequence_validator_t *validator,
    const ccsds_primary_header_t *header) {
    const uint16_t next = ccsds_sequence_advance_modulo(header->sequence_count, 1U);
    uint16_t state = (uint16_t)(CCSDS_SEQUENCE_INITIALIZED_MASK | next);
    if (header->sequence_flags == 1U || header->sequence_flags == 0U) {
        state = (uint16_t)(state | CCSDS_SEQUENCE_OPEN_MASK);
    }
    validator->state = state;
}
#endif
