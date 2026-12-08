// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_INTERNAL_CORE_HEADER_ADAPTERS_H
#define CCSDSPACK_INTERNAL_CORE_HEADER_ADAPTERS_H

#include "CCSDSHeader.h"

namespace ccsds::detail {
  // Field mapping only. The caller retains object-status checks and
  // delegates wire validation to the checked C11 boundary.
  static inline ccsds_primary_header_t toCoreHeader(const Header &header) noexcept {
    return {header.getVersionNumber(), header.getType(),
            header.getSecondaryHeaderFlag(), header.getAPID(),
            header.getSequenceFlags(), header.getSequenceCount(),
            header.getDataLength()};
  }

  static inline ccsds_primary_header_t toCoreHeader(const PrimaryHeader &header) noexcept {
    return {header.versionNumber, header.type, header.secondaryHeaderFlag,
            header.APID, header.sequenceFlags, header.sequenceCount,
            header.dataLength};
  }

  static inline PrimaryHeader fromCoreHeader(const ccsds_primary_header_t &header) {
    return {header.version_number, header.type, header.secondary_header_flag,
            header.apid, header.sequence_flags, header.sequence_count,
            header.data_length};
  }
}
#endif
