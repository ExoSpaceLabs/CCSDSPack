// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0
#ifndef CCSDSPACK_INTERNAL_CORE_HEADER_FIELD_LIST_H
#define CCSDSPACK_INTERNAL_CORE_HEADER_FIELD_LIST_H

// Source-private initializer lists, NOT general expression macros.
// Argument must be a stable, side-effect-free lvalue. These map fields
// only; validation and INVALID Header object policy remain at the caller.
//
// A returning aggregate helper (#225/#231) repeatedly regressed Manager
// reassembly. Preserve direct list initialization at each use, including
// the existing local return wrappers, without a second field-order list.
#define CCSDSPACK_CORE_HEADER_FIELDS(header) \
    (header).getVersionNumber(), (header).getType(), \
    (header).getSecondaryHeaderFlag(), (header).getAPID(), \
    (header).getSequenceFlags(), (header).getSequenceCount(), \
    (header).getDataLength()

#define CCSDSPACK_CPP_PRIMARY_FIELDS(core) \
    (core).version_number, (core).type, (core).secondary_header_flag, \
    (core).apid, (core).sequence_flags, (core).sequence_count, \
    (core).data_length

#endif
