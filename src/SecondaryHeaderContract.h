// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#ifndef CCSDSPACK_INTERNAL_SECONDARY_HEADER_CONTRACT_H
#define CCSDSPACK_INTERNAL_SECONDARY_HEADER_CONTRACT_H

#include "CCSDSPacket.h"
#include "PusSecondaryHeaders.h"

// C++ object compatibility, not a C11 wire rule. Keep the comparison
// order and typed-view checks shared by Manager binding and Validator.
namespace ccsds::detail {
  inline bool sameSecondaryContract(const ccsds::Packet &lhs,
                             const ccsds::Packet &rhs) noexcept {
    const auto lhsHeader = lhs.getSecondaryHeader();
    const auto rhsHeader = rhs.getSecondaryHeader();
    if (static_cast<bool>(lhsHeader) != static_cast<bool>(rhsHeader)) return false;
    if (!lhsHeader) return true;
    const auto *lhsPus = lhsHeader->asPusHeader();
    const auto *rhsPus = rhsHeader->asPusHeader();
    if (lhsHeader->getType() != rhsHeader->getType()
        || lhsHeader->getDirection() != rhsHeader->getDirection()
        || static_cast<bool>(lhsPus) != static_cast<bool>(rhsPus)
        || lhsHeader->isPusHeader() != rhsHeader->isPusHeader()) {
      return false;
    }
    if (!lhsPus) return true;
    return ccsds::pus::sameTailoring(*lhsPus, *rhsPus);
  }
}

#endif
