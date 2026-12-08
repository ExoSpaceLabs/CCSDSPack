// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

// Implementation-only initializer fragments. Intentionally re-includable:
// each consumer includes this after its normal headers and undefines the
// macros when finished, including the installed inline tailoring validator.
// Not supported API. Use only stable lvalues for CUC/time arguments.
// Direct aggregate initialization avoids the temporary copies observed
// with returning nested PODs in D-04.2. No wire validation is performed.

#if defined(CCSDSPACK_DETAIL_CUC_FIELDS) || defined(CCSDSPACK_DETAIL_TIME_FIELDS) \
 || defined(CCSDSPACK_DETAIL_ATC_FIELDS) || defined(CCSDSPACK_DETAIL_ATM_FIELDS) \
 || defined(CCSDSPACK_DETAIL_CTM_FIELDS)
#error "PUS core field-list macros must be undefined after each use scope"
#endif

#define CCSDSPACK_DETAIL_CUC_FIELDS(cuc) \
  static_cast<ccsds_cuc_epoch_t>((cuc).epoch), \
  static_cast<ccsds_cuc_pfield_mode_t>((cuc).pField), \
  (cuc).coarseOctets, (cuc).fineOctets

// Both time structures use the same named scalar fields.
#define CCSDSPACK_DETAIL_TIME_FIELDS(value) (value).coarse, (value).fine

#define CCSDSPACK_DETAIL_ATC_FIELDS(width, spare) (width), (spare)
#define CCSDSPACK_DETAIL_ATM_FIELDS(width, subcounter, timestamp, cuc, spare) \
  (width), static_cast<std::uint8_t>((subcounter) ? 1U : 0U), \
  static_cast<std::uint8_t>((timestamp) ? 1U : 0U), \
  {CCSDSPACK_DETAIL_CUC_FIELDS(cuc)}, (spare)
#define CCSDSPACK_DETAIL_CTM_FIELDS(timestamp, cuc, spare) \
  static_cast<std::uint8_t>((timestamp) ? 1U : 0U), \
  {CCSDSPACK_DETAIL_CUC_FIELDS(cuc)}, (spare)
