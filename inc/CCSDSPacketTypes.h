// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#ifndef CCSDS_PACKET_TYPES_H
#define CCSDS_PACKET_TYPES_H

#include <cstdint>
#include "ccsdspack/c/packet_direction.h"

namespace ccsds {

  /** @brief Generic CCSDS packet direction derived from the primary-header Packet Type. */
  enum class PacketDirection : std::uint8_t {
    Unspecified = CCSDS_PACKET_DIRECTION_UNSPECIFIED,
    Telemetry = CCSDS_PACKET_DIRECTION_TELEMETRY,
    Telecommand = CCSDS_PACKET_DIRECTION_TELECOMMAND
  };

  /** @brief Packet-level CCSDSPack error-control trailer selection. */
  enum class PacketErrorControlMode : std::uint8_t {
    None = 0,
    CRC16 = 1
  };

  /** @brief Converts a concrete direction to the CCSDS primary-header Packet Type bit. */
  [[nodiscard]] constexpr std::uint8_t packetTypeForDirection(
      const PacketDirection direction) noexcept {
    return ccsds_packet_type_for_direction(static_cast<std::uint8_t>(direction));
  }

  /** @brief Converts the CCSDS primary-header Packet Type bit to a direction. */
  [[nodiscard]] constexpr PacketDirection directionForPacketType(
      const std::uint8_t packetType) noexcept {
    return static_cast<PacketDirection>(ccsds_direction_for_packet_type(packetType));
  }

} // namespace ccsds

#endif // CCSDS_PACKET_TYPES_H
