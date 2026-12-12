// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_C_PACKET_DIRECTION_H
#define CCSDSPACK_C_PACKET_DIRECTION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#define CCSDSPACK_DIRECTION_INLINE static constexpr
#else
#define CCSDSPACK_DIRECTION_INLINE static inline
#endif

enum {
    CCSDS_PACKET_DIRECTION_UNSPECIFIED = 0U,
    CCSDS_PACKET_DIRECTION_TELEMETRY = 1U,
    CCSDS_PACKET_DIRECTION_TELECOMMAND = 2U
};

/** @brief Whether direction denotes a concrete TM or TC packet. */
CCSDSPACK_DIRECTION_INLINE int ccsds_packet_direction_is_concrete(
    const uint8_t direction) {
    return direction == CCSDS_PACKET_DIRECTION_TELEMETRY
        || direction == CCSDS_PACKET_DIRECTION_TELECOMMAND;
}

/** @brief Map TC to one and other values to zero; not a validity check. */
CCSDSPACK_DIRECTION_INLINE uint8_t ccsds_packet_type_for_direction(
    const uint8_t direction) {
    return direction == CCSDS_PACKET_DIRECTION_TELECOMMAND ? 1U : 0U;
}

/** @brief Map zero to TM and nonzero to TC; does not validate field width. */
CCSDSPACK_DIRECTION_INLINE uint8_t ccsds_direction_for_packet_type(
    const uint8_t packet_type) {
    return packet_type == 0U ? CCSDS_PACKET_DIRECTION_TELEMETRY
                            : CCSDS_PACKET_DIRECTION_TELECOMMAND;
}

#undef CCSDSPACK_DIRECTION_INLINE
#ifdef __cplusplus
}
#endif
#endif
