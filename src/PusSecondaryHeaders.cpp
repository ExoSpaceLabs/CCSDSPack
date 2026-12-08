// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include "PusSecondaryHeaders.h"
#include "c/pus_layout.h"
#include "ccsdspack/c/pus_tc.h"
#include "ccsdspack/c/bytes.h"
#include "ccsdspack/c/pus_tm.h"
#include "ccsdspack/c/cuc.h"
#include <array>
#include <utility>
#include "ccsdspack/detail/PusCoreFieldLists.h"

// Preserve direct initialization in both TC adapters.
#define CCSDSPACK_INTERNAL_TC_VALUE_FIELDS \
    m_acknowledgementFlags, m_serviceType, m_serviceSubtype, m_sourceId

namespace {
  ccsds::Error pusTcDecodeError(const ccsds_status_t status, const bool revisionA) {
    using ccsds::Error;
    using ccsds::ErrorCode;
    switch (status) {
      case CCSDS_STATUS_PUS_INVALID_IDENTIFIER_WIDTH:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "PUS-A TC source-ID width must be 0, 1, 2, or 4 octets.");
      case CCSDS_STATUS_PUS_SIZE_MISMATCH:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     revisionA ? "PUS-A TC secondary-header size mismatch."
                               : "PUS-C TC secondary-header size mismatch.");
      case CCSDS_STATUS_PUS_INVALID_VERSION:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     revisionA ? "PUS-A TC reserved bit or version is invalid."
                               : "PUS-C TC version is invalid.");
      case CCSDS_STATUS_PUS_NONZERO_SPARE:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "PUS TC secondary-header spare octets must be zero.");
      case CCSDS_STATUS_NULL_POINTER:
        return Error(ErrorCode::NULL_POINTER, "PUS TC core received a null pointer.");
      default:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "PUS TC secondary-header decoding failed.");
    }
  }

  ccsds::Error pusTmDecodeError(const ccsds_status_t status, const bool revisionA) {
    using ccsds::Error;
    using ccsds::ErrorCode;
    switch (status) {
      case CCSDS_STATUS_PUS_INVALID_IDENTIFIER_WIDTH:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "PUS-A TM destination-ID width must be 0, 1, 2, or 4 octets.");
      case CCSDS_STATUS_PUS_DISABLED_TIME_CONFIG:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     revisionA
                       ? "Disabled PUS-A TM time requires an empty CUC configuration."
                       : "Disabled PUS-C TM time requires an empty CUC configuration.");
      case CCSDS_STATUS_CUC_INVALID_EPOCH:
        return Error(ErrorCode::INVALID_DATA,
                     "CUC requires the CCSDS-1958 or an agency-defined epoch.");
      case CCSDS_STATUS_CUC_INVALID_PFIELD_MODE:
        return Error(ErrorCode::INVALID_DATA, "CUC P-field policy is invalid.");
      case CCSDS_STATUS_CUC_INVALID_COARSE_WIDTH:
        return Error(ErrorCode::INVALID_DATA,
                     "Basic CUC coarse time requires 1 to 4 octets.");
      case CCSDS_STATUS_CUC_INVALID_FINE_WIDTH:
        return Error(ErrorCode::INVALID_DATA,
                     "Basic CUC fine time requires 0 to 3 octets.");
      case CCSDS_STATUS_PUS_INVALID_BOOLEAN:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     revisionA ? "Invalid PUS-A TM tailoring."
                               : "Invalid PUS-C TM tailoring.");
      case CCSDS_STATUS_PUS_SIZE_MISMATCH:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     revisionA ? "PUS-A TM secondary-header size mismatch."
                               : "PUS-C TM secondary-header size mismatch.");
      case CCSDS_STATUS_PUS_INVALID_VERSION:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     revisionA ? "PUS-A TM reserved bits or version are invalid."
                               : "PUS-C TM version is invalid.");
      case CCSDS_STATUS_PUS_NONZERO_SPARE:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "PUS TM secondary-header spare octets must be zero.");
      case CCSDS_STATUS_CUC_PFIELD_MISMATCH:
        return Error(ErrorCode::INVALID_DATA,
                     "CUC P-field does not match the configured epoch or widths.");
      case CCSDS_STATUS_CUC_SIZE_MISMATCH:
        return Error(ErrorCode::INVALID_DATA,
                     "CUC encoded size does not match the configured layout.");
      case CCSDS_STATUS_NULL_POINTER:
        return Error(ErrorCode::NULL_POINTER, "PUS TM core received a null pointer.");
      default:
        return Error(ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "PUS TM secondary-header decoding failed.");
    }
  }

  // Compile-time codec selection: no indirect calls or revision dispatch
  // in the timed path. The C11 codec owns wire validation and encoding.
  template <auto Size, auto Encode, typename Fields, typename Tailoring>
  inline std::vector<std::uint8_t> encodePus(
      const Fields &fields, const Tailoring &tailoring) {
    std::vector<std::uint8_t> bytes(Size(&tailoring));
    std::size_t written = 0U;
    if (bytes.empty()
        || Encode(&fields, &tailoring, bytes.data(), bytes.size(), &written)
             != CCSDS_STATUS_OK
        || written != bytes.size()) {
      return {};
    }
    return bytes;
  }

  template <typename Fields, auto Decode, auto MapError, bool RevisionA,
            typename Tailoring, typename Commit>
  inline ccsds::ResultBool decodePus(
      const std::vector<std::uint8_t> &data, const Tailoring &tailoring,
      Commit &&commit) {
    Fields fields{};
    const auto status = Decode(data.data(), data.size(), &tailoring, &fields);
    if (status != CCSDS_STATUS_OK) return MapError(status, RevisionA);

    // All member writes are after successful checked decoding.
    commit(fields);
    return true;
  }

  inline void commitTcFields(const ccsds_pus_tc_fields_t &fields,
      std::uint8_t &ack, std::uint8_t &service, std::uint8_t &subtype,
      std::uint32_t &source) noexcept {
    ack = fields.acknowledgement_flags;
    service = fields.service_type;
    subtype = fields.service_subtype;
    source = fields.source_id;
  }

  template <typename Fields>
  inline void commitTmCommonFields(const Fields &fields,
      std::uint8_t &service, std::uint8_t &subtype,
      std::uint32_t &destination, ccsds::time::CucTime &timestamp) noexcept {
    service = fields.service_type;
    subtype = fields.service_subtype;
    destination = fields.destination_id;
    timestamp = {CCSDSPACK_DETAIL_TIME_FIELDS(fields.timestamp)};
  }

#ifndef CCSDS_MCU
  ccsds::Result<std::uint64_t> requiredUnsigned(const ccsds::Config &config,
                                                const char *key,
                                                const std::uint64_t maximum,
                                                int (*wireValid)(std::uint64_t) = nullptr) {
    RET_IF_ERR_MSG(!config.isKey(key), ccsds::ErrorCode::CONFIG_FILE_ERROR,
                   std::string{"Config: Missing uint field: "} + key);
    const auto unsignedResult = config.get<std::uint64_t>(key);
    if (unsignedResult) {
      RET_IF_ERR_MSG(unsignedResult.value() > maximum
                     || (wireValid && !wireValid(unsignedResult.value())),
                     ccsds::ErrorCode::CONFIG_FILE_ERROR,
                     std::string{"Config: Out-of-range uint field: "} + key);
      return unsignedResult.value();
    }
    const auto intResult = config.get<int>(key);
    RET_IF_ERR_MSG(!intResult || intResult.value() < 0
                   || static_cast<std::uint64_t>(intResult.value()) > maximum
                   || (wireValid && !wireValid(static_cast<std::uint64_t>(intResult.value()))),
                   ccsds::ErrorCode::CONFIG_FILE_ERROR,
                   std::string{"Config: Invalid unsigned field: "} + key);
    return static_cast<std::uint64_t>(intResult.value());
  }

  ccsds::Result<std::uint64_t> optionalUnsigned(const ccsds::Config &config,
                                                const char *key,
                                                const std::uint64_t maximum,
                                                const std::uint64_t fallback) {
    if (!config.isKey(key)) return fallback;
    return requiredUnsigned(config, key, maximum);
  }
#endif
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::pus::SecondaryHeader::loadFromConfig(const ccsds::Config &config) {
  RET_IF_ERR_MSG(!config.isKey("secondary_header_type"), ErrorCode::CONFIG_FILE_ERROR,
                 "Config: Missing string field: secondary_header_type");
  const auto type = config.get<std::string>("secondary_header_type");
  RET_IF_ERR_MSG(!type || type.value() != getType(), ErrorCode::CONFIG_FILE_ERROR,
                 "Config: secondary_header_type does not match the concrete PUS header.");

  std::uint64_t spare{};
  ASSIGN_CP(spare, optionalUnsigned(config, "secondary_header_spare_octets", UINT8_MAX,
                                   m_secondaryHeaderSpareOctets));
  m_secondaryHeaderSpareOctets = static_cast<std::uint8_t>(spare);
  return true;
}
#endif

bool ccsds::pus::SecondaryHeader::identifierFits(const std::uint32_t value,
                                                  const std::uint8_t octets) const {
  // Width and value representability are C11 PUS protocol rules.
  return ccsds_pus_identifier_fits(value, octets) != 0;
}

void ccsds::pus::SecondaryHeader::appendIdentifier(std::vector<std::uint8_t> &bytes,
                                                    const std::uint32_t value,
                                                    const std::uint8_t octets) {
  // The legacy void API cannot report failure. Reject invalid input
  // before touching the destination; checked body helpers report errors.
  if (!ccsds_pus_identifier_fits(value, octets) || octets == 0U) return;
  std::array<std::uint8_t, sizeof(value)> encoded{};
  ccsds_store_be_uint(encoded.data(), octets, value);
  bytes.insert(bytes.end(), encoded.begin(), encoded.begin() + octets);
}

std::uint32_t ccsds::pus::SecondaryHeader::readIdentifier(
    const std::vector<std::uint8_t> &bytes, const std::size_t offset,
    const std::uint8_t octets) {
  // Check before pointer arithmetic. Zero is also the legacy return
  // value for an absent identifier; checked parsers reject bad spans first.
  if (!ccsds_pus_identifier_width_is_valid(octets)
      || offset > bytes.size() || octets > bytes.size() - offset
      || octets == 0U) return 0U;
  return static_cast<std::uint32_t>(
    ccsds_load_be_uint(bytes.data() + offset, octets));
}

bool ccsds::pus::SecondaryHeader::trailingSpareIsZero(
    const std::vector<std::uint8_t> &bytes) const {
  // Preserve the C++ empty-vector/no-spare case without passing a null
  // pointer to the C11 predicate, which intentionally rejects null input.
  if (bytes.empty()) return m_secondaryHeaderSpareOctets == 0U;
  return ccsds_pus_spare_is_zero(
    bytes.data(), bytes.size(), m_secondaryHeaderSpareOctets) != 0;
}

ccsds::pus::TcSecondaryHeader::TcSecondaryHeader(
    const std::uint8_t sourceIdOctets, const std::uint8_t spareOctets,
    const std::uint8_t serviceType, const std::uint8_t serviceSubtype,
    const std::uint32_t sourceId, const std::uint8_t acknowledgementFlags)
  : SecondaryHeader(spareOctets), m_sourceIdOctets(sourceIdOctets),
    m_acknowledgementFlags(acknowledgementFlags), m_serviceType(serviceType),
    m_serviceSubtype(serviceSubtype), m_sourceId(sourceId) {}

ccsds::ResultBool ccsds::pus::TcSecondaryHeader::setAcknowledgementFlags(
    const std::uint8_t flags) {
  RET_IF_ERR_MSG(!ccsds_pus_acknowledgement_flags_is_valid(flags), ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS acknowledgement flags exceed four bits.");
  m_acknowledgementFlags = flags;
  return true;
}

ccsds::ResultBool ccsds::pus::TcSecondaryHeader::setSourceId(const std::uint32_t value) {
  RET_IF_ERR_MSG(!identifierFits(value, m_sourceIdOctets),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS source ID does not fit the configured width.");
  m_sourceId = value;
  return true;
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::pus::TcSecondaryHeader::loadFromConfig(
    const ccsds::Config &config) {
  FORWARD_RESULT(SecondaryHeader::loadFromConfig(config));

  if (getRevision() == Revision::A) {
    std::uint64_t width{};
    ASSIGN_CP(width, optionalUnsigned(config, "pus_source_id_octets",
                                      CCSDS_PUS_IDENTIFIER_OCTETS_MAX, m_sourceIdOctets));
    RET_IF_ERR_MSG(!validIdentifierWidth(static_cast<std::uint8_t>(width)),
                   ErrorCode::CONFIG_FILE_ERROR,
                   "Config: pus_source_id_octets must be 0, 1, 2, or 4.");
    m_sourceIdOctets = static_cast<std::uint8_t>(width);
  } else if (config.isKey("pus_source_id_octets")) {
    std::uint64_t width{};
    ASSIGN_CP(width, requiredUnsigned(config, "pus_source_id_octets",
                                      CCSDS_PUS_IDENTIFIER_OCTETS_MAX));
    RET_IF_ERR_MSG(!ccsds_pus_c_identifier_width_is_valid(width), ErrorCode::CONFIG_FILE_ERROR,
                   "Config: PUS-C TC source ID is fixed at two octets.");
  }

  std::uint64_t serviceType{};
  std::uint64_t serviceSubtype{};
  std::uint64_t acknowledgementFlags{};
  std::uint64_t sourceId{};
  ASSIGN_CP(serviceType, requiredUnsigned(config, "pus_service_type", UINT8_MAX));
  ASSIGN_CP(serviceSubtype, requiredUnsigned(config, "pus_service_subtype", UINT8_MAX));
  ASSIGN_CP(acknowledgementFlags,
            requiredUnsigned(config, "pus_acknowledgement_flags", UINT64_MAX,
                             ccsds_pus_acknowledgement_flags_is_valid));
  ASSIGN_CP(sourceId, requiredUnsigned(config, "pus_source_id", UINT32_MAX));
  m_serviceType = static_cast<std::uint8_t>(serviceType);
  m_serviceSubtype = static_cast<std::uint8_t>(serviceSubtype);
  FORWARD_RESULT(setAcknowledgementFlags(static_cast<std::uint8_t>(acknowledgementFlags)));
  FORWARD_RESULT(setSourceId(static_cast<std::uint32_t>(sourceId)));
  return true;
}
#endif

std::uint16_t ccsds::pus::TcSecondaryHeader::tcSize() const {
  return static_cast<std::uint16_t>(
    ccsds_internal_pus_tc_size(m_sourceIdOctets, m_secondaryHeaderSpareOctets));
}

void ccsds::pus::TcSecondaryHeader::appendTcBody(std::vector<std::uint8_t> &bytes) const {
  // Reject unsupported widths/overflow before modifying any caller bytes.
  if (!identifierFits(m_sourceId, m_sourceIdOctets)) return;
  bytes.push_back(m_serviceType);
  bytes.push_back(m_serviceSubtype);
  appendIdentifier(bytes, m_sourceId, m_sourceIdOctets);
  bytes.insert(bytes.end(), m_secondaryHeaderSpareOctets, 0U);
}

ccsds::ResultBool ccsds::pus::TcSecondaryHeader::parseTcBody(
    const std::vector<std::uint8_t> &data, const std::size_t offset) {
  RET_IF_ERR_MSG(data.size() != tcSize(), ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TC secondary-header size does not match its tailoring.");
  RET_IF_ERR_MSG(!trailingSpareIsZero(data), ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TC secondary-header spare octets must be zero.");
  RET_IF_ERR_MSG(!ccsds_pus_identifier_width_is_valid(m_sourceIdOctets),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TC source-ID width must be 0, 1, 2, or 4 octets.");
  const auto bodyEnd = data.size() - m_secondaryHeaderSpareOctets;
  RET_IF_ERR_MSG(offset > bodyEnd
                   || static_cast<std::size_t>(2U) + m_sourceIdOctets > bodyEnd - offset,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TC secondary-header size does not match its tailoring.");
  const auto source = readIdentifier(data, offset + 2U, m_sourceIdOctets);
  m_serviceType = data[offset];
  m_serviceSubtype = data[offset + 1U];
  m_sourceId = source;
  return true;
}

ccsds::pus::TmSecondaryHeader::TmSecondaryHeader(
    const std::uint8_t destinationIdOctets, const bool timestampPresent,
    time::CucConfiguration cuc, const std::uint8_t spareOctets,
    const std::uint8_t serviceType, const std::uint8_t serviceSubtype,
    const std::uint32_t destinationId, time::CucTime timestamp)
  : SecondaryHeader(spareOctets), m_destinationIdOctets(destinationIdOctets),
    m_timestampPresent(timestampPresent), m_cuc(std::move(cuc)),
    m_serviceType(serviceType), m_serviceSubtype(serviceSubtype),
    m_destinationId(destinationId), m_timestamp(std::move(timestamp)) {}

ccsds::ResultBool ccsds::pus::TmSecondaryHeader::setDestinationId(const std::uint32_t value) {
  RET_IF_ERR_MSG(!identifierFits(value, m_destinationIdOctets),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS destination ID does not fit the configured width.");
  m_destinationId = value;
  return true;
}

ccsds::ResultBool ccsds::pus::TmSecondaryHeader::setTimestamp(
    const time::CucTime &timestamp) {
  RET_IF_ERR_MSG(!m_timestampPresent,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TM timestamp is disabled by the active tailoring.");
  // Basic CUC occupies at most 1 P-field + 4 coarse + 3 fine octets.
  // Validate with the same C11 codec as packet serialization, but do not
  // allocate a vector just to discard its contents after validation.
  std::array<std::uint8_t, 8U> scratch{};
  const auto encoded = time::serialize(
    timestamp, m_cuc, scratch.data(), scratch.size());
  if (!encoded) {
    return Error{ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Invalid PUS TM CUC timestamp: " + encoded.error().message()};
  }
  m_timestamp = timestamp;
  return true;
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::pus::TmSecondaryHeader::loadFromConfig(
    const ccsds::Config &config) {
  FORWARD_RESULT(SecondaryHeader::loadFromConfig(config));

  if (getRevision() == Revision::A) {
    std::uint64_t width{};
    ASSIGN_CP(width, optionalUnsigned(config, "pus_destination_id_octets",
                                      CCSDS_PUS_IDENTIFIER_OCTETS_MAX,
                                     m_destinationIdOctets));
    RET_IF_ERR_MSG(!validIdentifierWidth(static_cast<std::uint8_t>(width)),
                   ErrorCode::CONFIG_FILE_ERROR,
                   "Config: pus_destination_id_octets must be 0, 1, 2, or 4.");
    m_destinationIdOctets = static_cast<std::uint8_t>(width);
  } else if (config.isKey("pus_destination_id_octets")) {
    std::uint64_t width{};
    ASSIGN_CP(width, requiredUnsigned(config, "pus_destination_id_octets",
                                      CCSDS_PUS_IDENTIFIER_OCTETS_MAX));
    RET_IF_ERR_MSG(!ccsds_pus_c_identifier_width_is_valid(width), ErrorCode::CONFIG_FILE_ERROR,
                   "Config: PUS-C TM destination ID is fixed at two octets.");
  }

  if (config.isKey("pus_time_format")) {
    const auto format = config.get<std::string>("pus_time_format");
    RET_IF_ERR_MSG(!format, ErrorCode::CONFIG_FILE_ERROR,
                   "Config: invalid pus_time_format.");
    if (format.value() == "none") {
      m_timestampPresent = false;
      m_cuc = {};
      RET_IF_ERR_MSG(config.isKey("pus_time_epoch") || config.isKey("pus_time_p_field")
                     || config.isKey("pus_time_coarse_octets")
                     || config.isKey("pus_time_fine_octets")
                     || config.isKey("pus_time_coarse") || config.isKey("pus_time_fine"),
                     ErrorCode::CONFIG_FILE_ERROR,
                     "Config: disabled PUS time cannot contain CUC fields.");
    } else if (format.value() == "cuc") {
      m_timestampPresent = true;
      RET_IF_ERR_MSG(!config.isKey("pus_time_epoch") || !config.isKey("pus_time_p_field")
                     || !config.isKey("pus_time_coarse_octets")
                     || !config.isKey("pus_time_fine_octets"),
                     ErrorCode::CONFIG_FILE_ERROR,
                     "Config: CUC tailoring requires epoch, P-field, coarse, and fine width fields.");
      const auto epoch = config.get<std::string>("pus_time_epoch");
      const auto pField = config.get<std::string>("pus_time_p_field");
      RET_IF_ERR_MSG(!epoch || !pField, ErrorCode::CONFIG_FILE_ERROR,
                     "Config: invalid PUS CUC string field.");
      m_cuc.epoch = epoch.value() == "ccsds-1958-tai" ? time::Epoch::Ccsds1958Tai
                    : epoch.value() == "agency-defined" ? time::Epoch::AgencyDefined
                    : time::Epoch::Unspecified;
      m_cuc.pField = pField.value() == "implicit" ? time::PFieldMode::Implicit
                     : pField.value() == "explicit" ? time::PFieldMode::Explicit
                     : static_cast<time::PFieldMode>(0xFFU);
      std::uint64_t coarse{};
      std::uint64_t fine{};
      ASSIGN_CP(coarse, requiredUnsigned(config, "pus_time_coarse_octets",
                                        CCSDS_CUC_COARSE_OCTETS_MAX));
      ASSIGN_CP(fine, requiredUnsigned(config, "pus_time_fine_octets",
                                      CCSDS_CUC_FINE_OCTETS_MAX));
      RET_IF_ERR_MSG(coarse < CCSDS_CUC_COARSE_OCTETS_MIN, ErrorCode::CONFIG_FILE_ERROR,
                     "Config: pus_time_coarse_octets must be 1..4.");
      m_cuc.coarseOctets = static_cast<std::uint8_t>(coarse);
      m_cuc.fineOctets = static_cast<std::uint8_t>(fine);
      FORWARD_RESULT(time::validate(m_cuc));
    } else {
      return Error{ErrorCode::CONFIG_FILE_ERROR,
                   "Config: pus_time_format must be 'none' or 'cuc'."};
    }
  }

  std::uint64_t serviceType{};
  std::uint64_t serviceSubtype{};
  std::uint64_t destinationId{};
  ASSIGN_CP(serviceType, requiredUnsigned(config, "pus_service_type", UINT8_MAX));
  ASSIGN_CP(serviceSubtype, requiredUnsigned(config, "pus_service_subtype", UINT8_MAX));
  ASSIGN_CP(destinationId, requiredUnsigned(config, "pus_destination_id", UINT32_MAX));
  m_serviceType = static_cast<std::uint8_t>(serviceType);
  m_serviceSubtype = static_cast<std::uint8_t>(serviceSubtype);
  FORWARD_RESULT(setDestinationId(static_cast<std::uint32_t>(destinationId)));

  if (m_timestampPresent) {
    time::CucTime timestamp;
    ASSIGN_CP(timestamp.coarse, requiredUnsigned(config, "pus_time_coarse",
        ccsds_cuc_maximum_for_octets(CCSDS_CUC_COARSE_OCTETS_MAX)));
    ASSIGN_CP(timestamp.fine, requiredUnsigned(config, "pus_time_fine",
        ccsds_cuc_maximum_for_octets(CCSDS_CUC_FINE_OCTETS_MAX)));
    FORWARD_RESULT(setTimestamp(timestamp));
  } else {
    m_timestamp = {};
  }
  return true;
}
#endif

ccsds::ResultBool ccsds::pus::TmSecondaryHeader::appendTmTail(
    std::vector<std::uint8_t> &bytes) const {
  // Complete CUC validation before modifying the caller's vector.
  std::array<std::uint8_t, 8U> timestampBytes{};
  std::size_t timestampSize = 0U;
  if (m_timestampPresent) {
    const auto encoded = time::serialize(
      m_timestamp, m_cuc, timestampBytes.data(), timestampBytes.size());
    if (!encoded) return encoded.error();
    timestampSize = encoded.value();
  }
  RET_IF_ERR_MSG(!identifierFits(m_destinationId, m_destinationIdOctets),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS destination ID does not fit the configured width.");
  appendIdentifier(bytes, m_destinationId, m_destinationIdOctets);
  bytes.insert(bytes.end(), timestampBytes.begin(),
               timestampBytes.begin() + static_cast<std::ptrdiff_t>(timestampSize));
  bytes.insert(bytes.end(), m_secondaryHeaderSpareOctets, 0U);
  return true;
}

ccsds::ResultBool ccsds::pus::TmSecondaryHeader::parseTmTail(
    const std::vector<std::uint8_t> &data, const std::size_t offset) {
  const auto tail = tmTailSize();
  RET_IF_ERR_MSG(offset > data.size() || tail != data.size() - offset,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TM secondary-header size does not match its tailoring.");
  RET_IF_ERR_MSG(!trailingSpareIsZero(data), ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TM secondary-header spare octets must be zero.");
  RET_IF_ERR_MSG(!ccsds_pus_identifier_width_is_valid(m_destinationIdOctets),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS TM destination-ID width must be 0, 1, 2, or 4 octets.");
  const auto destination = readIdentifier(data, offset, m_destinationIdOctets);
  time::CucTime timestamp{};
  if (m_timestampPresent) {
    const auto timestampOffset = offset + m_destinationIdOctets;
    const auto timestampSize = time::encodedSize(m_cuc);
    ASSIGN_CP(timestamp, time::deserialize(
      data.empty() ? data.data() : data.data() + timestampOffset,
      timestampSize, m_cuc));
  }
  // Decode is transactional with respect to both fields.
  m_destinationId = destination;
  m_timestamp = timestamp;
  return true;
}

std::uint16_t ccsds::pus::TmSecondaryHeader::tmTailSize() const {
  return static_cast<std::uint16_t>(ccsds_internal_pus_tm_tail_size(
    m_destinationIdOctets, m_timestampPresent ? time::encodedSize(m_cuc) : 0U,
    m_secondaryHeaderSpareOctets));
}

ccsds::pus::rev_a::TcHeader::TcHeader()
  : TcHeader(TcTailoring{}) {}

ccsds::pus::rev_a::TcHeader::TcHeader(
    const std::uint8_t serviceType, const std::uint8_t serviceSubtype,
    const std::uint32_t sourceId, const std::uint8_t acknowledgementFlags)
  : TcHeader(TcTailoring{}, serviceType, serviceSubtype, sourceId,
             acknowledgementFlags) {}

ccsds::pus::rev_a::TcHeader::TcHeader(
    TcTailoring tailoring, const std::uint8_t serviceType,
    const std::uint8_t serviceSubtype, const std::uint32_t sourceId,
    const std::uint8_t acknowledgementFlags)
  : TcSecondaryHeader(tailoring.sourceIdOctets, tailoring.secondaryHeaderSpareOctets,
                      serviceType, serviceSubtype, sourceId, acknowledgementFlags) {}

ccsds::ResultBool ccsds::pus::rev_a::TcHeader::deserialize(
    const std::vector<std::uint8_t> &data) {
  const ccsds_pus_a_tc_tailoring_t tailoring{
    CCSDSPACK_DETAIL_ATC_FIELDS(m_sourceIdOctets, m_secondaryHeaderSpareOctets)
  };
  return decodePus<ccsds_pus_tc_fields_t, ccsds_pus_a_tc_decode,
                   pusTcDecodeError, true>(data, tailoring, [this](const auto &fields) {
    commitTcFields(fields, m_acknowledgementFlags, m_serviceType,
                   m_serviceSubtype, m_sourceId);
  });
}

std::vector<std::uint8_t> ccsds::pus::rev_a::TcHeader::serialize() const {
  const ccsds_pus_a_tc_tailoring_t tailoring{
    CCSDSPACK_DETAIL_ATC_FIELDS(m_sourceIdOctets, m_secondaryHeaderSpareOctets)
  };
  const ccsds_pus_tc_fields_t fields{
    CCSDSPACK_INTERNAL_TC_VALUE_FIELDS
  };
  return encodePus<ccsds_pus_a_tc_encoded_size, ccsds_pus_a_tc_encode>(
    fields, tailoring);
}

ccsds::pus::rev_a::TmHeader::TmHeader()
  : TmHeader(TmTailoring{}) {}

ccsds::pus::rev_a::TmHeader::TmHeader(
    const std::uint8_t serviceType, const std::uint8_t serviceSubtype,
    const std::uint8_t packetSubcounter, const std::uint32_t destinationId,
    time::CucTime timestamp)
  : TmHeader(TmTailoring{}, serviceType, serviceSubtype, packetSubcounter,
             destinationId, std::move(timestamp)) {}

ccsds::pus::rev_a::TmHeader::TmHeader(
    TmTailoring tailoring, const std::uint8_t serviceType,
    const std::uint8_t serviceSubtype, const std::uint8_t packetSubcounter,
    const std::uint32_t destinationId, time::CucTime timestamp)
  : TmSecondaryHeader(tailoring.destinationIdOctets, tailoring.timestampPresent,
                      tailoring.cuc, tailoring.secondaryHeaderSpareOctets,
                      serviceType, serviceSubtype, destinationId, std::move(timestamp)),
    m_packetSubcounterPresent(tailoring.packetSubcounterPresent),
    m_packetSubcounter(packetSubcounter) {}

std::uint16_t ccsds::pus::rev_a::TmHeader::getSize() const {
  return static_cast<std::uint16_t>(
    ccsds_internal_pus_a_tm_size(m_packetSubcounterPresent ? 1U : 0U, tmTailSize()));
}

ccsds::ResultBool ccsds::pus::rev_a::TmHeader::deserialize(
    const std::vector<std::uint8_t> &data) {
  // The C11 decoder performs all wire/tailoring validation.
  const ccsds_pus_a_tm_tailoring_t tailoring{
    CCSDSPACK_DETAIL_ATM_FIELDS(m_destinationIdOctets,
      m_packetSubcounterPresent, m_timestampPresent, m_cuc,
      m_secondaryHeaderSpareOctets)
  };
  return decodePus<ccsds_pus_a_tm_fields_t, ccsds_pus_a_tm_decode,
                   pusTmDecodeError, true>(data, tailoring, [this](const auto &fields) {
    commitTmCommonFields(fields, m_serviceType, m_serviceSubtype,
                         m_destinationId, m_timestamp);
    m_packetSubcounter = fields.packet_subcounter;
  });
}

std::vector<std::uint8_t> ccsds::pus::rev_a::TmHeader::serialize() const {
  // The C11 encoder validates tailoring and wire fields in one operation.
  const ccsds_pus_a_tm_tailoring_t tailoring{
    CCSDSPACK_DETAIL_ATM_FIELDS(m_destinationIdOctets,
      m_packetSubcounterPresent, m_timestampPresent, m_cuc,
      m_secondaryHeaderSpareOctets)
  };
  const ccsds_pus_a_tm_fields_t fields{
    m_serviceType,
    m_serviceSubtype,
    m_packetSubcounter,
    m_destinationId,
    {CCSDSPACK_DETAIL_TIME_FIELDS(m_timestamp)}
  };
  return encodePus<ccsds_pus_a_tm_encoded_size, ccsds_pus_a_tm_encode>(
    fields, tailoring);
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::pus::rev_a::TmHeader::loadFromConfig(
    const ccsds::Config &config) {
  FORWARD_RESULT(TmSecondaryHeader::loadFromConfig(config));
  if (config.isKey("pus_a_tm_packet_subcounter_present")) {
    const auto enabled = config.get<bool>("pus_a_tm_packet_subcounter_present");
    RET_IF_ERR_MSG(!enabled, ErrorCode::CONFIG_FILE_ERROR,
                   "Config: pus_a_tm_packet_subcounter_present must be bool.");
    m_packetSubcounterPresent = enabled.value();
  }
  if (m_packetSubcounterPresent) {
    std::uint64_t subcounter{};
    ASSIGN_CP(subcounter, requiredUnsigned(config, "pus_packet_subcounter", UINT8_MAX));
    m_packetSubcounter = static_cast<std::uint8_t>(subcounter);
  } else {
    RET_IF_ERR_MSG(config.isKey("pus_packet_subcounter"), ErrorCode::CONFIG_FILE_ERROR,
                   "Config: disabled PUS-A packet subcounter cannot have a value.");
    m_packetSubcounter = 0U;
  }
  FORWARD_RESULT(validateTailoring(getTailoring()));
  return true;
}
#endif

ccsds::pus::rev_c::TcHeader::TcHeader()
  : TcHeader(TcTailoring{}) {}

ccsds::pus::rev_c::TcHeader::TcHeader(
    const std::uint8_t serviceType, const std::uint8_t serviceSubtype,
    const std::uint32_t sourceId, const std::uint8_t acknowledgementFlags)
  : TcHeader(TcTailoring{}, serviceType, serviceSubtype, sourceId,
             acknowledgementFlags) {}

ccsds::pus::rev_c::TcHeader::TcHeader(
    TcTailoring tailoring, const std::uint8_t serviceType,
    const std::uint8_t serviceSubtype, const std::uint32_t sourceId,
    const std::uint8_t acknowledgementFlags)
  : TcSecondaryHeader(CCSDS_PUS_C_IDENTIFIER_OCTETS, tailoring.secondaryHeaderSpareOctets, serviceType,
                      serviceSubtype, sourceId, acknowledgementFlags) {}

ccsds::ResultBool ccsds::pus::rev_c::TcHeader::deserialize(
    const std::vector<std::uint8_t> &data) {
  const ccsds_pus_c_tc_tailoring_t tailoring{m_secondaryHeaderSpareOctets};
  return decodePus<ccsds_pus_tc_fields_t, ccsds_pus_c_tc_decode,
                   pusTcDecodeError, false>(data, tailoring, [this](const auto &fields) {
    commitTcFields(fields, m_acknowledgementFlags, m_serviceType,
                   m_serviceSubtype, m_sourceId);
  });
}

std::vector<std::uint8_t> ccsds::pus::rev_c::TcHeader::serialize() const {
  const ccsds_pus_c_tc_tailoring_t tailoring{m_secondaryHeaderSpareOctets};
  const ccsds_pus_tc_fields_t fields{
    CCSDSPACK_INTERNAL_TC_VALUE_FIELDS
  };
  return encodePus<ccsds_pus_c_tc_encoded_size, ccsds_pus_c_tc_encode>(
    fields, tailoring);
}

ccsds::pus::rev_c::TmHeader::TmHeader()
  : TmHeader(TmTailoring{}) {}

ccsds::pus::rev_c::TmHeader::TmHeader(
    const std::uint8_t serviceType, const std::uint8_t serviceSubtype,
    const std::uint16_t messageTypeCounter, const std::uint32_t destinationId,
    const std::uint8_t timeReferenceStatus, time::CucTime timestamp)
  : TmHeader(TmTailoring{}, serviceType, serviceSubtype, messageTypeCounter,
             destinationId, timeReferenceStatus, std::move(timestamp)) {}

ccsds::pus::rev_c::TmHeader::TmHeader(
    TmTailoring tailoring, const std::uint8_t serviceType,
    const std::uint8_t serviceSubtype, const std::uint16_t messageTypeCounter,
    const std::uint32_t destinationId, const std::uint8_t timeReferenceStatus,
    time::CucTime timestamp)
  : TmSecondaryHeader(CCSDS_PUS_C_IDENTIFIER_OCTETS, tailoring.timestampPresent, tailoring.cuc,
                      tailoring.secondaryHeaderSpareOctets, serviceType,
                      serviceSubtype, destinationId, std::move(timestamp)),
    m_messageTypeCounter(messageTypeCounter), m_timeReferenceStatus(timeReferenceStatus) {}

ccsds::ResultBool ccsds::pus::rev_c::TmHeader::setTimeReferenceStatus(
    const std::uint8_t value) {
  RET_IF_ERR_MSG(!ccsds_pus_time_reference_status_is_valid(value), ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "PUS-C time-reference status exceeds four bits.");
  m_timeReferenceStatus = value;
  return true;
}

std::uint16_t ccsds::pus::rev_c::TmHeader::getSize() const {
  return static_cast<std::uint16_t>(ccsds_internal_pus_c_tm_size(tmTailSize()));
}

ccsds::ResultBool ccsds::pus::rev_c::TmHeader::deserialize(
    const std::vector<std::uint8_t> &data) {
  // The C11 decoder performs all wire/tailoring validation.
  const ccsds_pus_c_tm_tailoring_t tailoring{
    CCSDSPACK_DETAIL_CTM_FIELDS(m_timestampPresent, m_cuc,
      m_secondaryHeaderSpareOctets)
  };
  return decodePus<ccsds_pus_c_tm_fields_t, ccsds_pus_c_tm_decode,
                   pusTmDecodeError, false>(data, tailoring, [this](const auto &fields) {
    commitTmCommonFields(fields, m_serviceType, m_serviceSubtype,
                         m_destinationId, m_timestamp);
    m_timeReferenceStatus = fields.time_reference_status;
    m_messageTypeCounter = fields.message_type_counter;
  });
}

std::vector<std::uint8_t> ccsds::pus::rev_c::TmHeader::serialize() const {
  // The C11 encoder validates tailoring and wire fields in one operation.
  const ccsds_pus_c_tm_tailoring_t tailoring{
    CCSDSPACK_DETAIL_CTM_FIELDS(m_timestampPresent, m_cuc,
      m_secondaryHeaderSpareOctets)
  };
  const ccsds_pus_c_tm_fields_t fields{
    m_timeReferenceStatus,
    m_serviceType,
    m_serviceSubtype,
    m_messageTypeCounter,
    m_destinationId,
    {CCSDSPACK_DETAIL_TIME_FIELDS(m_timestamp)}
  };
  return encodePus<ccsds_pus_c_tm_encoded_size, ccsds_pus_c_tm_encode>(
    fields, tailoring);
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::pus::rev_c::TmHeader::loadFromConfig(
    const ccsds::Config &config) {
  FORWARD_RESULT(TmSecondaryHeader::loadFromConfig(config));
  std::uint64_t messageTypeCounter{};
  std::uint64_t timeReferenceStatus{};
  ASSIGN_CP(messageTypeCounter,
            requiredUnsigned(config, "pus_message_type_counter", UINT16_MAX));
  ASSIGN_CP(timeReferenceStatus,
            requiredUnsigned(config, "pus_time_reference_status", UINT64_MAX,
                             ccsds_pus_time_reference_status_is_valid));
  m_messageTypeCounter = static_cast<std::uint16_t>(messageTypeCounter);
  FORWARD_RESULT(setTimeReferenceStatus(static_cast<std::uint8_t>(timeReferenceStatus)));
  FORWARD_RESULT(validateTailoring(getTailoring()));
  return true;
}
#endif


std::shared_ptr<ccsds::SecondaryHeaderAbstract>
ccsds::pus::rev_a::TcHeader::clonePus() const {
  return std::make_shared<TcHeader>(*this);
}

std::shared_ptr<ccsds::SecondaryHeaderAbstract>
ccsds::pus::rev_a::TmHeader::clonePus() const {
  return std::make_shared<TmHeader>(*this);
}

std::shared_ptr<ccsds::SecondaryHeaderAbstract>
ccsds::pus::rev_c::TcHeader::clonePus() const {
  return std::make_shared<TcHeader>(*this);
}

std::shared_ptr<ccsds::SecondaryHeaderAbstract>
ccsds::pus::rev_c::TmHeader::clonePus() const {
  return std::make_shared<TmHeader>(*this);
}

#undef CCSDSPACK_INTERNAL_TC_VALUE_FIELDS
#undef CCSDSPACK_DETAIL_CUC_FIELDS
#undef CCSDSPACK_DETAIL_TIME_FIELDS
#undef CCSDSPACK_DETAIL_ATC_FIELDS
#undef CCSDSPACK_DETAIL_ATM_FIELDS
#undef CCSDSPACK_DETAIL_CTM_FIELDS
