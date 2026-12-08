// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include "CCSDSPacket.h"
#include "CCSDSDataField.h"
#include "CCSDSUtils.h"
#include "PusSecondaryHeaders.h"
#include "ccsdspack/c/packet_encode.h"
#include "ccsdspack/c/packet_view.h"
#include <algorithm>
#include <limits>
#include <utility>

#ifndef CCSDS_MCU
  #include "CCSDSConfig.h"
#endif

namespace {
  struct ParsedPacket {
    ccsds::Header header{};
    std::vector<std::uint8_t> dataField{};
    std::uint16_t receivedCRC{};
  };

  struct ParsedPacketView {
    ccsds::Header header{};
    ccsds_buffer_view_t dataField{};
    std::uint16_t receivedCRC{};
    std::size_t packetSize{};
  };

  ccsds_primary_header_t toCoreHeader(const ccsds::Header &header) noexcept {
    return {
      header.getVersionNumber(),
      header.getType(),
      header.getSecondaryHeaderFlag(),
      header.getAPID(),
      header.getSequenceFlags(),
      header.getSequenceCount(),
      header.getDataLength()
    };
  }

  ccsds_packet_error_control_t toCoreErrorControl(
      const ccsds::PacketErrorControlMode mode) noexcept {
    return mode == ccsds::PacketErrorControlMode::CRC16
      ? CCSDS_PACKET_ERROR_CONTROL_CRC16
      : CCSDS_PACKET_ERROR_CONTROL_NONE;
  }

  ccsds_crc16_config_t toCoreCrcConfig(const ccsds::CRC16Config &config) noexcept {
    return {config.polynomial, config.initialValue, config.finalXorValue};
  }

  ccsds::Error packetCoreError(const ccsds_status_t status,
                               const char *action) {
    ccsds::ErrorCode code = ccsds::ErrorCode::UNKNOWN_ERROR;
    switch (status) {
      case CCSDS_STATUS_INVALID_HEADER_DATA:
        code = ccsds::ErrorCode::INVALID_HEADER_DATA;
        break;
      case CCSDS_STATUS_INVALID_DATA:
      case CCSDS_STATUS_BUFFER_TOO_SMALL:
        code = ccsds::ErrorCode::INVALID_DATA;
        break;
      case CCSDS_STATUS_NULL_POINTER:
        code = ccsds::ErrorCode::NULL_POINTER;
        break;
      default:
        break;
    }
    return ccsds::Error{
      code,
      std::string(action) + ": " + ccsds_status_name(status)
    };
  }

  ccsds::Error packetViewError(const ccsds_status_t status) {
    if (status == CCSDS_STATUS_INVALID_CHECKSUM) {
      return ccsds::Error{
        ccsds::ErrorCode::INVALID_CHECKSUM,
        "Cannot deserialize packet: CRC16 packet error-control mismatch."
      };
    }

    const auto code = status <= CCSDS_STATUS_CONFIG_FILE_ERROR
      ? static_cast<ccsds::ErrorCode>(status)
      : ccsds::ErrorCode::UNKNOWN_ERROR;
    return ccsds::Error{
      code,
      std::string("Cannot deserialize packet: C packet-view validation failed: ")
        + ccsds_status_name(status)
    };
  }

  // Diagnostic strings remain part of the established C++ API. The source
  // of each decision is now the C11 parser's structured failure reason.
  ccsds::Error packetParseError(const ccsds_status_t status,
                                const ccsds_packet_parse_reason_t reason,
                                const bool split) {
    using ccsds::Error;
    using ccsds::ErrorCode;
    switch (reason) {
      case CCSDS_PACKET_PARSE_HEADER_SIZE:
        return {ErrorCode::INVALID_HEADER_DATA,
                split ? "Cannot deserialize packet: primary header must contain exactly six bytes."
                      : "Cannot deserialize packet: truncated CCSDS primary header."};
      case CCSDS_PACKET_PARSE_NULL_INPUT:
        return {ErrorCode::NULL_POINTER,
                "Cannot deserialize packet: raw buffer pointer is null."};
      case CCSDS_PACKET_PARSE_HEADER_INVALID:
        return {ErrorCode::INVALID_HEADER_DATA,
                "Cannot deserialize packet: invalid CCSDS primary header."};
      case CCSDS_PACKET_PARSE_VERSION:
        return {ErrorCode::INVALID_HEADER_DATA,
                "Cannot deserialize packet: unsupported CCSDS packet version."};
      case CCSDS_PACKET_PARSE_BODY_TRUNCATED:
        return {ErrorCode::INVALID_DATA,
                "Cannot deserialize packet: truncated packet body for Packet Data Length."};
      case CCSDS_PACKET_PARSE_BODY_SIZE_MISMATCH:
        return {ErrorCode::INVALID_DATA,
                "Cannot deserialize packet: packet body size does not match Packet Data Length."};
      case CCSDS_PACKET_PARSE_CRC_TRAILER_TOO_SHORT:
        return {ErrorCode::INVALID_DATA,
                "Cannot deserialize packet: CRC16 mode requires two packet error-control bytes."};
      case CCSDS_PACKET_PARSE_CRC_MISMATCH:
        return {ErrorCode::INVALID_CHECKSUM,
                "Cannot deserialize packet: CRC16 packet error-control mismatch."};
      case CCSDS_PACKET_PARSE_IDLE_SECONDARY_HEADER:
        return {ErrorCode::INVALID_HEADER_DATA,
                "Cannot deserialize Idle Packet: secondary-header flag must be zero."};
      case CCSDS_PACKET_PARSE_IDLE_DATA_REQUIRED:
        return {ErrorCode::INVALID_DATA,
                "Cannot deserialize Idle Packet: mission-defined idle user data is required."};
      case CCSDS_PACKET_PARSE_INVALID_POLICY:
      case CCSDS_PACKET_PARSE_OK:
        return packetViewError(status);
    }
    return packetViewError(status);
  }

  ccsds::Result<ParsedPacketView> validatePacketView(
      const std::uint8_t *data,
      const std::size_t size,
      const ccsds::PacketErrorControlMode mode,
      const ccsds::CRC16Config &crcConfig) {
    const auto coreCrc = toCoreCrcConfig(crcConfig);
    ccsds_packet_view_t view{};
    ccsds_packet_parse_reason_t reason = CCSDS_PACKET_PARSE_OK;
    const auto status = ccsds_packet_view_parse_ex(
      data, size, toCoreErrorControl(mode), &coreCrc, &view, &reason);
    if (status != CCSDS_STATUS_OK) return packetParseError(status, reason, false);

    ParsedPacketView parsed;
    const ccsds::PrimaryHeader header{
      view.primary_header.version_number,
      view.primary_header.type,
      view.primary_header.secondary_header_flag,
      view.primary_header.apid,
      view.primary_header.sequence_flags,
      view.primary_header.sequence_count,
      view.primary_header.data_length
    };
    const auto headerResult = parsed.header.setData(header);
    if (!headerResult) return headerResult.error();
    parsed.dataField = view.data_field;
    parsed.receivedCRC = view.received_crc16;
    parsed.packetSize = view.consumed;
    return parsed;
  }

  ccsds::ResultBool validatePacketForSerialization(
      const ccsds::Header &header,
      const ccsds::DataField &dataField) {
    RET_IF_ERR_MSG(header.getHeaderStatus() == ccsds::INVALID,
                   ccsds::ErrorCode::INVALID_HEADER_DATA,
                   "Cannot serialize packet: primary header is invalid.");
    RET_IF_ERR_MSG(!ccsds_packet_version_is_supported(header.getVersionNumber()),
                   ccsds::ErrorCode::INVALID_HEADER_DATA,
                   "Cannot serialize packet: unsupported CCSDS packet version.");

    if (header.getAPID() == ccsds::IDLE_APID) {
      RET_IF_ERR_MSG(!ccsds_packet_idle_secondary_header_is_valid(
                       header.getAPID(), header.getSecondaryHeaderFlag()),
                     ccsds::ErrorCode::INVALID_HEADER_DATA,
                     "Cannot serialize Idle Packet: secondary-header flag must be zero.");
      RET_IF_ERR_MSG(dataField.getSecondaryHeaderFlag(),
                     ccsds::ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                     "Cannot serialize Idle Packet with a secondary header.");
      RET_IF_ERR_MSG(!ccsds_packet_idle_data_is_valid(
                       header.getAPID(), dataField.getApplicationDataBytesSize()),
                     ccsds::ErrorCode::INVALID_DATA,
                     "Cannot serialize Idle Packet without mission-defined idle user data.");
      return true;
    }

    const auto secondary = dataField.getSecondaryHeader();
    RET_IF_ERR_MSG((header.getSecondaryHeaderFlag() != 0U) != static_cast<bool>(secondary),
                   ccsds::ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                   "Cannot serialize packet: primary-header flag and secondary-header state differ.");

    if (secondary && secondary->getDirection() != ccsds::PacketDirection::Unspecified) {
      RET_IF_ERR_MSG(header.getType()
                       != ccsds::packetTypeForDirection(secondary->getDirection()),
                     ccsds::ErrorCode::INVALID_HEADER_DATA,
                     "Cannot serialize packet: primary-header Packet Type differs from secondary-header direction.");
    }
    return true;
  }

  ccsds::Result<ParsedPacket> validatePacketBytes(
      const std::vector<std::uint8_t> &headerData,
      const std::vector<std::uint8_t> &packetData,
      const ccsds::PacketErrorControlMode mode,
      const ccsds::CRC16Config &crcConfig) {
    const auto coreCrc = toCoreCrcConfig(crcConfig);
    ccsds_packet_parts_view_t view{};
    ccsds_packet_parse_reason_t reason = CCSDS_PACKET_PARSE_OK;
    const auto status = ccsds_packet_parts_parse(
      headerData.data(), headerData.size(),
      packetData.data(), packetData.size(),
      toCoreErrorControl(mode), &coreCrc, &view, &reason);
    if (status != CCSDS_STATUS_OK) return packetParseError(status, reason, true);

    ParsedPacket parsed;
    const ccsds::PrimaryHeader header{
      view.primary_header.version_number,
      view.primary_header.type,
      view.primary_header.secondary_header_flag,
      view.primary_header.apid,
      view.primary_header.sequence_flags,
      view.primary_header.sequence_count,
      view.primary_header.data_length
    };
    const auto headerResult = parsed.header.setData(header);
    if (!headerResult) return headerResult.error();
    if (view.data_field.size != 0U) {
      parsed.dataField.assign(view.data_field.data,
                              view.data_field.data + view.data_field.size);
    }
    parsed.receivedCRC = view.received_crc16;
    return parsed;
  }

#ifndef CCSDS_MCU
  ccsds::Result<ccsds::PacketErrorControlMode> packetErrorControlFromConfig(
      const ccsds::Config &cfg) {
    if (!cfg.isKey("ccsds_packet_error_control")) return ccsds::PacketErrorControlMode::CRC16;
    const auto mode = cfg.get<std::string>("ccsds_packet_error_control");
    RET_IF_ERR_MSG(!mode, ccsds::ErrorCode::CONFIG_FILE_ERROR,
                   "Config: invalid ccsds_packet_error_control.");
    if (mode.value() == "crc16") return ccsds::PacketErrorControlMode::CRC16;
    if (mode.value() == "none") return ccsds::PacketErrorControlMode::None;
    return ccsds::Error{ccsds::ErrorCode::CONFIG_FILE_ERROR,
                        "Config: ccsds_packet_error_control must be 'none' or 'crc16'."};
  }
#endif
}

ccsds::ResultBool ccsds::Packet::finalizeDataFieldParts(
    const std::vector<std::uint8_t> &secondaryHeader,
    const ccsds_buffer_view_t applicationData) {
  const auto dataFieldSize = secondaryHeader.size() + applicationData.size;
  const auto packetDataFieldSize = dataFieldSize + getPacketErrorControlSize();
  constexpr auto maximumPacketDataFieldSize =
    static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max()) + 1U;

  RET_IF_ERR_MSG(packetDataFieldSize == 0U, ErrorCode::INVALID_DATA,
                 "Cannot finalize packet: Packet Data Field is empty.");
  RET_IF_ERR_MSG(packetDataFieldSize > maximumPacketDataFieldSize, ErrorCode::INVALID_DATA,
                 "Cannot finalize packet: Packet Data Field exceeds the CCSDS length field.");

  auto coreHeader = toCoreHeader(m_primaryHeader);
  const ccsds_packet_data_parts_t coreDataField{
    {
      secondaryHeader.empty() ? nullptr : secondaryHeader.data(),
      secondaryHeader.size()
    },
    applicationData
  };
  const auto coreCrc = toCoreCrcConfig(m_CRC16Config);
  std::uint16_t crc = 0U;
  std::size_t serializedSize = 0U;
  const auto status = ccsds_packet_finalize_parts(
    &coreHeader,
    m_primaryHeader.getSequenceCount(),
    coreDataField,
    toCoreErrorControl(getPacketErrorControlMode()),
    &coreCrc,
    &crc,
    &serializedSize);
  if (status != CCSDS_STATUS_OK) {
    return packetCoreError(status, "Cannot finalize packet");
  }

  RET_IF_ERR_MSG(serializedSize
                   != CCSDS_PRIMARY_HEADER_SIZE + packetDataFieldSize,
                 ErrorCode::INVALID_DATA,
                 "Cannot finalize packet: C core returned an unexpected packet size.");

  m_primaryHeader.setDataLength(coreHeader.data_length);
  FORWARD_RESULT(m_primaryHeader.setSequenceCount(coreHeader.sequence_count));
  m_CRC16 = crc;
  return true;
}

ccsds::ResultBool ccsds::Packet::update() {
  m_wireFinalized = false;
  FORWARD_RESULT(validatePacketForSerialization(m_primaryHeader, m_dataField));

  // This is explicit finalization, not a cached one-time operation. Callbacks
  // remain opt-in to automatic mode; manual mode finalizes existing bytes only.
  if (m_enableUpdatePacket) m_dataField.update();
  const auto secondaryHeader = m_dataField.getSecondaryHeaderBytes();
  const auto secondary = m_dataField.getSecondaryHeader();
  RET_IF_ERR_MSG(secondary && secondaryHeader.size() != secondary->getSize(),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Secondary header serialization failed or returned an unexpected size.");
  const auto application = m_dataField.getApplicationDataView();
  const auto capacity = static_cast<std::size_t>(m_dataField.getDataFieldAbsoluteBytesSize());
  RET_IF_ERR_MSG(secondaryHeader.size() > capacity
                   || application.size > capacity - secondaryHeader.size(),
                 ErrorCode::INVALID_DATA,
                 "Serialized packet data field exceeds its configured capacity.");

  // Never use cached CRC/length after callers can mutate public Header,
  // DataField, or shared secondary-header objects without notifying Packet.
  FORWARD_RESULT(finalizeDataFieldParts(secondaryHeader, application));
  m_sequenceCounter = static_cast<std::uint16_t>(
    (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
    | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK));
  m_wireFinalized = true;
  return true;
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::Packet::loadFromConfigFile(const std::string &configPath) {
  ccsds::Config cfg;
  FORWARD_RESULT(cfg.load(configPath));
  return loadFromConfig(cfg);
}

ccsds::ResultBool ccsds::Packet::loadFromConfig(const ccsds::Config &cfg) {
  // Stage all ordinary Packet, DataField, header, CRC and capacity mutations.
  // This retains the registered custom-header factory and any existing
  // mission policy while guaranteeing that validation errors leave *this
  // unchanged. The in-place path never invokes a legacy update callback.
  Packet staged = *this;
  FORWARD_RESULT(staged.loadFromConfigInPlace(cfg));
  *this = std::move(staged);
  return true;
}

ccsds::ResultBool ccsds::Packet::loadFromConfigInPlace(const ccsds::Config &cfg) {
  m_wireFinalized = false;
  int versionNumber{};
  int APID{};
  bool segmented{};
  bool configuredType{false};
  const bool hasConfiguredType = cfg.isKey("ccsds_type");

  RET_IF_ERR_MSG(!cfg.isKey("ccsds_version_number"), ErrorCode::CONFIG_FILE_ERROR,
                 "Config: Missing int field: ccsds_version_number");
  RET_IF_ERR_MSG(!cfg.isKey("ccsds_APID"), ErrorCode::CONFIG_FILE_ERROR,
                 "Config: Missing int field: ccsds_APID");
  RET_IF_ERR_MSG(!cfg.isKey("ccsds_segmented"), ErrorCode::CONFIG_FILE_ERROR,
                 "Config: Missing bool field: ccsds_segmented");

  ASSIGN_CP(versionNumber, cfg.get<int>("ccsds_version_number"));
  ASSIGN_CP(APID, cfg.get<int>("ccsds_APID"));
  ASSIGN_CP(segmented, cfg.get<bool>("ccsds_segmented"));
  if (hasConfiguredType) ASSIGN_CP(configuredType, cfg.get<bool>("ccsds_type"));

  RET_IF_ERR_MSG(!ccsds_packet_version_is_supported(static_cast<std::uint64_t>(versionNumber)),
                 ErrorCode::CONFIG_FILE_ERROR,
                 "Config: ccsds_version_number must be 0 for CCSDS 133.0-B-2 Space Packets");
  RET_IF_ERR_MSG(APID < 0 || APID > static_cast<int>(IDLE_APID), ErrorCode::CONFIG_FILE_ERROR,
                 "Config: ccsds_APID must be between 0 and 2047");

  FORWARD_RESULT(m_primaryHeader.setVersionNumber(static_cast<std::uint8_t>(versionNumber)));
  if (hasConfiguredType) FORWARD_RESULT(m_primaryHeader.setType(static_cast<std::uint8_t>(configuredType)));
  FORWARD_RESULT(m_primaryHeader.setAPID(static_cast<std::uint16_t>(APID)));

  PacketErrorControlMode errorControl{};
  ASSIGN_CP(errorControl, packetErrorControlFromConfig(cfg));
  setPacketErrorControlMode(errorControl);

  const auto sequenceFlag = segmented ? FIRST_SEGMENT : UNSEGMENTED;
  const auto sequenceCount = static_cast<std::uint16_t>(segmented ? 1U : 0U);
  FORWARD_RESULT(m_primaryHeader.setSequenceFlags(sequenceFlag));
  FORWARD_RESULT(m_primaryHeader.setSequenceCount(sequenceCount));
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (sequenceCount & SEQUENCE_COUNT_MASK);

  if (cfg.isKey("data_field_size")) {
    int dataFieldSize{};
    ASSIGN_CP(dataFieldSize, cfg.get<int>("data_field_size"));
    RET_IF_ERR_MSG(dataFieldSize < 0 || dataFieldSize > std::numeric_limits<std::uint16_t>::max(),
                   ErrorCode::CONFIG_FILE_ERROR,
                   "Config: data_field_size must be between 0 and 65535");
    m_dataField.setDataPacketSize(static_cast<std::uint16_t>(dataFieldSize));
  }

  bool defineSecondaryHeader{false};
  if (cfg.isKey("define_secondary_header")) {
    ASSIGN_CP(defineSecondaryHeader, cfg.get<bool>("define_secondary_header"));
  }

  if (defineSecondaryHeader) {
    FORWARD_RESULT(m_dataField.setSecondaryHeader(cfg));
    const auto secondary = m_dataField.getSecondaryHeader();
    RET_IF_ERR_MSG(!secondary, ErrorCode::CONFIG_FILE_ERROR,
                   "Config: define_secondary_header did not create a header.");
    const auto declaredDirection = secondary->getDirection();
    if (hasConfiguredType && declaredDirection != PacketDirection::Unspecified) {
      RET_IF_ERR_MSG(static_cast<std::uint8_t>(configuredType)
                       != packetTypeForDirection(declaredDirection),
                     ErrorCode::CONFIG_FILE_ERROR,
                     "Config: ccsds_type contradicts the concrete secondary-header direction.");
    }
    FORWARD_RESULT(setSecondaryHeader(secondary));
  } else {
    FORWARD_RESULT(setSecondaryHeader(nullptr));
    RET_IF_ERR_MSG(!hasConfiguredType && APID != static_cast<int>(IDLE_APID),
                   ErrorCode::CONFIG_FILE_ERROR,
                   "Config: direction-neutral packets require ccsds_type.");
  }

  if (cfg.isKey("application_data")) {
    std::vector<std::uint8_t> applicationData{};
    ASSIGN_CP(applicationData, cfg.get<std::vector<std::uint8_t>>("application_data"));
    FORWARD_RESULT(m_dataField.setApplicationData(applicationData));
  }

  if (m_primaryHeader.getAPID() == IDLE_APID) {
    const auto idleResult = validatePacketForSerialization(m_primaryHeader, m_dataField);
    if (!idleResult) {
      return Error{ErrorCode::CONFIG_FILE_ERROR,
                   "Config: invalid Idle Packet: " + idleResult.error().message()};
    }
  }
  return true;
}
#endif

std::uint16_t ccsds::Packet::getCRC() {
  return static_cast<const Packet &>(*this).getCRC();
}

std::uint16_t ccsds::Packet::getCRC() const {
  if (getPacketErrorControlMode() == PacketErrorControlMode::None
      || m_primaryHeader.getHeaderStatus() == INVALID) return 0U;
  return m_CRC16;
}

std::uint16_t ccsds::Packet::getDataFieldMaximumSize() const {
  return m_dataField.getDataFieldAvailableBytesSize();
}

bool ccsds::Packet::getSecondaryHeaderFlag() {
  return static_cast<const Packet &>(*this).getSecondaryHeaderFlag();
}

bool ccsds::Packet::getSecondaryHeaderFlag() const {
  return m_primaryHeader.getSecondaryHeaderFlag() != 0U;
}

std::vector<std::uint8_t> ccsds::Packet::getCRCVectorBytes() {
  return static_cast<const Packet &>(*this).getCRCVectorBytes();
}

std::vector<std::uint8_t> ccsds::Packet::getCRCVectorBytes() const {
  if (getPacketErrorControlMode() == PacketErrorControlMode::None
      || m_primaryHeader.getHeaderStatus() == INVALID) return {};
  return {static_cast<std::uint8_t>((m_CRC16 >> 8U) & 0xFFU),
          static_cast<std::uint8_t>(m_CRC16 & 0xFFU)};
}

ccsds::DataField &ccsds::Packet::getDataField() {
  m_mutableStateExposed = true;
  return m_dataField;
}
const ccsds::DataField &ccsds::Packet::getDataField() const { return m_dataField; }
ccsds::Header &ccsds::Packet::getPrimaryHeader() {
  m_mutableStateExposed = true;
  return m_primaryHeader;
}
const ccsds::Header &ccsds::Packet::getPrimaryHeader() const { return m_primaryHeader; }

std::uint64_t ccsds::Packet::getPrimaryHeader64bit() {
  return static_cast<const Packet &>(*this).getPrimaryHeader64bit();
}

std::uint64_t ccsds::Packet::getPrimaryHeader64bit() const {
  return m_primaryHeader.getFullHeader();
}

std::vector<std::uint8_t> ccsds::Packet::getPrimaryHeaderBytes() {
  return static_cast<const Packet &>(*this).getPrimaryHeaderBytes();
}

std::vector<std::uint8_t> ccsds::Packet::getPrimaryHeaderBytes() const {
  return m_primaryHeader.serialize();
}

std::shared_ptr<ccsds::SecondaryHeaderAbstract> ccsds::Packet::getSecondaryHeader() {
  m_mutableStateExposed = true;
  return m_dataField.getSecondaryHeader();
}

std::shared_ptr<const ccsds::SecondaryHeaderAbstract> ccsds::Packet::getSecondaryHeader() const {
  return m_dataField.getSecondaryHeader();
}

std::vector<std::uint8_t> ccsds::Packet::getSecondaryHeaderBytes() {
  return static_cast<const Packet &>(*this).getSecondaryHeaderBytes();
}

std::vector<std::uint8_t> ccsds::Packet::getSecondaryHeaderBytes() const {
  return m_dataField.getSecondaryHeaderBytes();
}

std::vector<std::uint8_t> ccsds::Packet::getApplicationDataBytes() {
  return static_cast<const Packet &>(*this).getApplicationDataBytes();
}

std::vector<std::uint8_t> ccsds::Packet::getApplicationDataBytes() const {
  return m_dataField.getApplicationData();
}

std::vector<std::uint8_t> ccsds::Packet::getFullDataFieldBytes() {
  return static_cast<const Packet &>(*this).getFullDataFieldBytes();
}

std::vector<std::uint8_t> ccsds::Packet::getFullDataFieldBytes() const {
  auto data = m_dataField.getSecondaryHeaderBytes();
  const auto applicationData = m_dataField.getApplicationData();
  data.insert(data.end(), applicationData.begin(), applicationData.end());
  return data;
}

ccsds::Result<std::size_t> ccsds::Packet::serializePrepared(
    std::uint8_t *output, const std::size_t capacity) const {
  FORWARD_RESULT(validatePacketForSerialization(m_primaryHeader, m_dataField));
  RET_IF_ERR_MSG(output == nullptr, ErrorCode::NULL_POINTER,
                 "Cannot serialize packet: output buffer pointer is null.");

  const auto secondaryHeader = m_dataField.getSecondaryHeaderBytes();
  const auto secondary = m_dataField.getSecondaryHeader();
  RET_IF_ERR_MSG(secondary && secondaryHeader.size() != secondary->getSize(),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Secondary header serialization failed or returned an unexpected size.");
  const auto applicationData = m_dataField.getApplicationDataView();
  const auto configuredCapacity =
    static_cast<std::size_t>(m_dataField.getDataFieldAbsoluteBytesSize());
  RET_IF_ERR_MSG(secondaryHeader.size() > configuredCapacity
                   || applicationData.size > configuredCapacity - secondaryHeader.size(),
                 ErrorCode::INVALID_DATA,
                 "Serialized packet data field exceeds its configured capacity.");

  const auto dataFieldSize = secondaryHeader.size() + applicationData.size;
  const auto packetDataFieldSize = dataFieldSize + getPacketErrorControlSize();
  constexpr auto maximumPacketDataFieldSize =
    static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max()) + 1U;
  RET_IF_ERR_MSG(packetDataFieldSize == 0U, ErrorCode::INVALID_DATA,
                 "Cannot serialize packet: Packet Data Field is empty.");
  RET_IF_ERR_MSG(packetDataFieldSize > maximumPacketDataFieldSize, ErrorCode::INVALID_DATA,
                 "Cannot serialize packet: Packet Data Field exceeds the CCSDS length field.");
  RET_IF_ERR_MSG(static_cast<std::size_t>(m_primaryHeader.getDataLength()) + 1U
                   != packetDataFieldSize,
                 ErrorCode::INVALID_DATA,
                 "Cannot serialize packet: Packet Data Length does not match the finalized data field.");

  const auto required = CCSDS_PRIMARY_HEADER_SIZE + packetDataFieldSize;
  RET_IF_ERR_MSG(capacity < required, ErrorCode::INVALID_DATA,
                 "Cannot serialize packet: output buffer is too small.");

  const auto coreHeader = toCoreHeader(m_primaryHeader);
  const ccsds_packet_data_parts_t coreDataField{
    {secondaryHeader.empty() ? nullptr : secondaryHeader.data(), secondaryHeader.size()},
    applicationData
  };
  std::size_t written = 0U;
  const auto status = ccsds_packet_encode_parts(
    &coreHeader, coreDataField,
    toCoreErrorControl(getPacketErrorControlMode()), m_CRC16,
    output, capacity, &written);
  if (status != CCSDS_STATUS_OK)
    return packetCoreError(status, "Cannot serialize packet");
  RET_IF_ERR_MSG(written != required, ErrorCode::INVALID_DATA,
                 "Cannot serialize packet: C core returned an unexpected packet size.");
  return written;
}

ccsds::ResultBool ccsds::Packet::validateManualFinalization() const {
  // No callbacks on the shared secondary header, and no changes to *this.
  // Manual mode preserves an already-finalized packet, not a stale CRC.
  Packet computed = *this;
  computed.setUpdatePacketEnable(false);
  FORWARD_RESULT(computed.update());
  RET_IF_ERR_MSG(
    computed.m_primaryHeader.getDataLength() != m_primaryHeader.getDataLength(),
    ErrorCode::INVALID_DATA,
    "Cannot serialize packet: Packet Data Length does not match the finalized data field.");
  RET_IF_ERR_MSG(
    getPacketErrorControlMode() == PacketErrorControlMode::CRC16
      && computed.m_CRC16 != m_CRC16,
    ErrorCode::INVALID_CHECKSUM,
    "Cannot serialize packet: packet error-control CRC16 does not match current data.");
  return true;
}

ccsds::Result<std::size_t> ccsds::Packet::serialize(
    std::uint8_t *output, const std::size_t capacity) {
  RET_IF_ERR_MSG(output == nullptr, ErrorCode::NULL_POINTER,
                 "Cannot serialize packet: output buffer pointer is null.");
  RET_IF_ERR_MSG(capacity < getSerializedSize(), ErrorCode::INVALID_DATA,
                 "Cannot serialize packet: output buffer is too small.");
  if (m_enableUpdatePacket) {
    if (!canReuseFinalization()) FORWARD_RESULT(update());
  } else {
    if (!canReuseFinalization()) FORWARD_RESULT(validateManualFinalization());
  }
  return serializePrepared(output, capacity);
}

ccsds::ResultBuffer ccsds::Packet::serialize() {
  if (m_enableUpdatePacket) {
    if (!canReuseFinalization()) FORWARD_RESULT(update());
  } else {
    if (!canReuseFinalization()) FORWARD_RESULT(validateManualFinalization());
  }
  std::vector<std::uint8_t> packet(getSerializedSize());
  const auto written = serializePrepared(packet.data(), packet.size());
  if (!written) return written.error();
  packet.resize(written.value());
  return packet;
}

ccsds::Result<std::size_t> ccsds::Packet::serializeSnapshot(
    std::uint8_t *output, const std::size_t capacity) const {
  Packet staged = *this;
  staged.setUpdatePacketEnable(false);  // disables legacy mutating callbacks
  FORWARD_RESULT(staged.update());       // recomputes local C11 header and CRC
  return staged.serializePrepared(output, capacity);
}

ccsds::ResultBuffer ccsds::Packet::serializeSnapshot() const {
  Packet staged = *this;
  staged.setUpdatePacketEnable(false);
  FORWARD_RESULT(staged.update());
  std::vector<std::uint8_t> bytes(staged.getSerializedSize());
  const auto written = staged.serializePrepared(bytes.data(), bytes.size());
  if (!written) return written.error();
  bytes.resize(written.value());
  return bytes;
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBoundedWithSecondaryHeader(
    const std::uint8_t *data,
    const std::size_t size,
    const std::shared_ptr<SecondaryHeaderAbstract> &prototype,
    const std::int32_t customHeaderSize) {
  RET_IF_ERR_MSG(!prototype, ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize packet: secondary-header prototype is null.");

  const auto validated =
    validatePacketView(data, size, getPacketErrorControlMode(), m_CRC16Config);
  if (!validated) return validated.error();
  const auto parsed = validated.value();

  RET_IF_ERR_MSG(parsed.header.getSecondaryHeaderFlag() == 0U,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize typed secondary header: CCSDS secondary-header flag is zero.");
  if (prototype->getDirection() != PacketDirection::Unspecified) {
    RET_IF_ERR_MSG(parsed.header.getType()
                     != packetTypeForDirection(prototype->getDirection()),
                   ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                   "Secondary-header direction does not match the CCSDS Packet Type.");
  }

  DataField parsedField = m_dataField;
  parsedField.clearContent();
  std::shared_ptr<SecondaryHeaderAbstract> secondaryHeader;
  if (const auto *pusPrototype = prototype->asPusHeader()) {
    auto cloneResult = parsedField.getPusSecondaryHeaderFactory().clone(*pusPrototype);
    if (!cloneResult) return cloneResult.error();
    secondaryHeader = cloneResult.value();
  } else {
    RET_IF_ERR_MSG(!parsedField.getSecondaryHeaderFactory().typeIsRegistered(prototype->getType()),
                   ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                   "Cannot deserialize packet: custom secondary-header type is not registered: "
                     + prototype->getType());
    secondaryHeader = parsedField.getSecondaryHeaderFactory().create(prototype->getType());
  }
  RET_IF_ERR_MSG(!secondaryHeader, ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize packet: failed to create secondary-header parser.");

  std::size_t secondaryHeaderSize = secondaryHeader->getSize();
  if (!secondaryHeader->asPusHeader() && secondaryHeader->variableLength
      && customHeaderSize > 0) {
    secondaryHeaderSize = static_cast<std::size_t>(customHeaderSize);
  }
  RET_IF_ERR_MSG(secondaryHeaderSize > parsed.dataField.size,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize packet: secondary header exceeds the packet data field.");

  std::vector<std::uint8_t> secondaryBytes;
  if (secondaryHeaderSize != 0U) {
    secondaryBytes.assign(parsed.dataField.data,
                          parsed.dataField.data + secondaryHeaderSize);
  }
  FORWARD_RESULT(secondaryHeader->deserialize(secondaryBytes));
  FORWARD_RESULT(parsedField.setSecondaryHeader(secondaryHeader));

  const auto applicationSize = parsed.dataField.size - secondaryHeaderSize;
  if (applicationSize == 0U) {
    FORWARD_RESULT(parsedField.setApplicationData(std::vector<std::uint8_t>{}));
  } else {
    FORWARD_RESULT(parsedField.setApplicationData(
      parsed.dataField.data + secondaryHeaderSize, applicationSize));
  }

  m_primaryHeader = parsed.header;
  m_dataField = std::move(parsedField);
  m_CRC16 = parsed.receivedCRC;
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  m_wireFinalized = true;
  return parsed.packetSize;
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBounded(
    const std::vector<std::uint8_t> &data) {
  return deserializeBounded(data.data(), data.size());
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBounded(
    const std::uint8_t *data, const std::size_t size) {
  if (const auto prototype = m_dataField.getSecondaryHeader()) {
    return deserializeBoundedWithSecondaryHeader(data, size, prototype);
  }

  const auto validated =
    validatePacketView(data, size, getPacketErrorControlMode(), m_CRC16Config);
  if (!validated) return validated.error();
  const auto parsed = validated.value();

  RET_IF_ERR_MSG(parsed.header.getSecondaryHeaderFlag() != 0U,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Packet declares a secondary header; install a parser or use a typed/explicit-size overload.");

  DataField parsedField = m_dataField;
  parsedField.clearContent();
  if (parsed.dataField.size == 0U) {
    FORWARD_RESULT(parsedField.setApplicationData(std::vector<std::uint8_t>{}));
  } else {
    FORWARD_RESULT(parsedField.setApplicationData(
      parsed.dataField.data, parsed.dataField.size));
  }

  m_primaryHeader = parsed.header;
  m_dataField = std::move(parsedField);
  m_CRC16 = parsed.receivedCRC;
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  m_wireFinalized = true;
  return parsed.packetSize;
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBounded(
    const std::vector<std::uint8_t> &data, const std::string &headerType,
    const std::int32_t headerSize) {
  return deserializeBounded(data.data(), data.size(), headerType, headerSize);
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBounded(
    const std::uint8_t *data, const std::size_t size,
    const std::string &headerType, const std::int32_t headerSize) {
  RET_IF_ERR_MSG(headerType == "BufferHeader", ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize packet: BufferHeader requires an explicit byte size.");
  const bool isPus = pus::SecondaryHeaderFactory::isPusSelector(headerType);
  RET_IF_ERR_MSG(isPus
                   ? !m_dataField.getPusSecondaryHeaderFactory().typeIsSupported(headerType)
                   : !m_dataField.getSecondaryHeaderFactory().typeIsRegistered(headerType),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize packet: unsupported secondary header: " + headerType);

  std::shared_ptr<SecondaryHeaderAbstract> prototype;
  const auto installed = m_dataField.getSecondaryHeader();
  if (isPus && installed && installed->asPusHeader() && installed->getType() == headerType) {
    prototype = installed;
  } else if (isPus) {
    auto createResult = m_dataField.getPusSecondaryHeaderFactory().create(headerType);
    if (!createResult) return createResult.error();
    prototype = createResult.value();
  } else {
    prototype = m_dataField.getSecondaryHeaderFactory().create(headerType);
  }
  return deserializeBoundedWithSecondaryHeader(data, size, prototype, headerSize);
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBounded(
    const std::vector<std::uint8_t> &data, const std::uint16_t headerDataSizeBytes) {
  return deserializeBounded(data.data(), data.size(), headerDataSizeBytes);
}

ccsds::Result<std::size_t> ccsds::Packet::deserializeBounded(
    const std::uint8_t *data, const std::size_t size,
    const std::uint16_t headerDataSizeBytes) {
  const auto validated =
    validatePacketView(data, size, getPacketErrorControlMode(), m_CRC16Config);
  if (!validated) return validated.error();
  const auto parsed = validated.value();

  RET_IF_ERR_MSG(parsed.header.getSecondaryHeaderFlag() == 0U && headerDataSizeBytes != 0U,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize opaque secondary header: CCSDS flag is zero.");
  RET_IF_ERR_MSG(static_cast<std::size_t>(headerDataSizeBytes) > parsed.dataField.size,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Cannot deserialize packet: secondary-header size exceeds the packet data field.");

  DataField parsedField = m_dataField;
  parsedField.clearContent();
  if (headerDataSizeBytes != 0U) {
    FORWARD_RESULT(parsedField.setSecondaryHeader(
      parsed.dataField.data, static_cast<std::size_t>(headerDataSizeBytes)));
  }

  const auto applicationSize =
    parsed.dataField.size - static_cast<std::size_t>(headerDataSizeBytes);
  if (applicationSize == 0U) {
    FORWARD_RESULT(parsedField.setApplicationData(std::vector<std::uint8_t>{}));
  } else {
    FORWARD_RESULT(parsedField.setApplicationData(
      parsed.dataField.data + headerDataSizeBytes, applicationSize));
  }

  m_primaryHeader = parsed.header;
  m_dataField = std::move(parsedField);
  m_CRC16 = parsed.receivedCRC;
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  m_wireFinalized = true;
  return parsed.packetSize;
}

ccsds::ResultBool ccsds::Packet::deserialize(const std::vector<std::uint8_t> &data) {
  return deserialize(data.data(), data.size());
}

ccsds::ResultBool ccsds::Packet::deserialize(
    const std::uint8_t *data, const std::size_t size) {
  const auto result = deserializeBounded(data, size);
  if (!result) return result.error();
  return true;
}

ccsds::ResultBool ccsds::Packet::deserialize(
    const std::vector<std::uint8_t> &data,
    const std::string &headerType,
    const std::int32_t headerSize) {
  return deserialize(data.data(), data.size(), headerType, headerSize);
}

ccsds::ResultBool ccsds::Packet::deserialize(
    const std::uint8_t *data, const std::size_t size,
    const std::string &headerType,
    const std::int32_t headerSize) {
  const auto result = deserializeBounded(data, size, headerType, headerSize);
  if (!result) return result.error();
  return true;
}

ccsds::ResultBool ccsds::Packet::deserialize(
    const std::vector<std::uint8_t> &data,
    const std::uint16_t headerDataSizeBytes) {
  return deserialize(data.data(), data.size(), headerDataSizeBytes);
}

ccsds::ResultBool ccsds::Packet::deserialize(
    const std::uint8_t *data, const std::size_t size,
    const std::uint16_t headerDataSizeBytes) {
  const auto result = deserializeBounded(data, size, headerDataSizeBytes);
  if (!result) return result.error();
  return true;
}

ccsds::ResultBool ccsds::Packet::deserialize(const std::vector<std::uint8_t> &headerData,
                                              const std::vector<std::uint8_t> &data) {
  const auto validated = validatePacketBytes(headerData, data,
                                             getPacketErrorControlMode(), m_CRC16Config);
  if (!validated) return validated.error();
  auto parsed = validated.value();
  RET_IF_ERR_MSG(parsed.header.getSecondaryHeaderFlag() != 0U,
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Packet declares a secondary header; install a parser or use a typed/explicit-size overload.");

  DataField parsedField = m_dataField;
  parsedField.clearContent();
  FORWARD_RESULT(parsedField.setApplicationData(parsed.dataField));
  m_primaryHeader = parsed.header;
  m_dataField = std::move(parsedField);
  m_CRC16 = parsed.receivedCRC;
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  m_wireFinalized = true;
  return true;
}

std::uint16_t ccsds::Packet::getFullPacketLength() {
  return static_cast<const Packet &>(*this).getFullPacketLength();
}

std::uint16_t ccsds::Packet::getFullPacketLength() const {
  return static_cast<std::uint16_t>(
    std::min<std::size_t>(getSerializedSize(), std::numeric_limits<std::uint16_t>::max()));
}

ccsds::ResultBool ccsds::Packet::setPrimaryHeader(const std::uint64_t data) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_primaryHeader.setData(data));
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  return true;
}

ccsds::ResultBool ccsds::Packet::setPrimaryHeader(const std::vector<std::uint8_t> &data) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_primaryHeader.deserialize(data));
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  return true;
}

void ccsds::Packet::setPrimaryHeader(const Header &header) {
  m_wireFinalized = false;
  m_primaryHeader = header;
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
}

ccsds::ResultBool ccsds::Packet::setPrimaryHeader(const PrimaryHeader data) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_primaryHeader.setData(data));
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK)
                      | (m_primaryHeader.getSequenceCount() & SEQUENCE_COUNT_MASK);
  return true;
}

ccsds::ResultBool ccsds::Packet::setSecondaryHeader(
    const std::shared_ptr<SecondaryHeaderAbstract> &header) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setSecondaryHeader(header));
  FORWARD_RESULT(m_primaryHeader.setSecondaryHeaderFlag(header ? 1U : 0U));
  if (header && header->getDirection() != PacketDirection::Unspecified) {
    FORWARD_RESULT(m_primaryHeader.setType(packetTypeForDirection(header->getDirection())));
  }
  return true;
}

ccsds::ResultBool ccsds::Packet::setSecondaryHeader(
    const std::vector<std::uint8_t> &data, const std::string &headerType) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setSecondaryHeader(data, headerType));
  return setSecondaryHeader(m_dataField.getSecondaryHeader());
}

ccsds::ResultBool ccsds::Packet::setSecondaryHeader(const std::uint8_t *pData,
                                                     const std::size_t sizeData,
                                                     const std::string &headerType) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setSecondaryHeader(pData, sizeData, headerType));
  return setSecondaryHeader(m_dataField.getSecondaryHeader());
}

ccsds::ResultBool ccsds::Packet::setSecondaryHeader(
    const std::vector<std::uint8_t> &data) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setSecondaryHeader(data));
  return setSecondaryHeader(m_dataField.getSecondaryHeader());
}

ccsds::ResultBool ccsds::Packet::setSecondaryHeader(const std::uint8_t *pData,
                                                     const std::size_t sizeData) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setSecondaryHeader(pData, sizeData));
  return setSecondaryHeader(m_dataField.getSecondaryHeader());
}

ccsds::ResultBool ccsds::Packet::setApplicationData(
    const std::vector<std::uint8_t> &data) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setApplicationData(data));
  return true;
}

ccsds::ResultBool ccsds::Packet::setApplicationData(const std::uint8_t *pData,
                                                     const std::size_t sizeData) {
  m_wireFinalized = false;
  FORWARD_RESULT(m_dataField.setApplicationData(pData, sizeData));
  return true;
}

void ccsds::Packet::setSequenceFlags(const ESequenceFlag flags) {
  m_wireFinalized = false;
  if (!m_primaryHeader.setSequenceFlags(flags)) return;
}

ccsds::ResultBool ccsds::Packet::setSequenceCount(const std::uint16_t count) {
  m_wireFinalized = false;
  RET_IF_ERR_MSG(!ccsds_sequence_count_is_representable(count), ErrorCode::INVALID_HEADER_DATA,
                 "Unable to set sequence count above 16383");
  FORWARD_RESULT(m_primaryHeader.setSequenceCount(count));
  m_sequenceCounter = (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK) | count;
  return true;
}

void ccsds::Packet::setDataFieldSize(const std::uint16_t size) {
  m_wireFinalized = false;
  m_dataField.setDataPacketSize(size);
}

void ccsds::Packet::setUpdatePacketEnable(const bool enable) {
  m_enableUpdatePacket = enable;
  m_dataField.setSecondaryHeaderAutoUpdateStatus(enable);
}

void ccsds::Packet::setPacketErrorControlMode(const PacketErrorControlMode mode) {
  m_wireFinalized = false;
  if (mode == PacketErrorControlMode::None) {
    m_sequenceCounter |= PACKET_ERROR_CONTROL_DISABLED_MASK;
    m_CRC16 = 0U;
  } else {
    m_sequenceCounter &= static_cast<std::uint16_t>(~PACKET_ERROR_CONTROL_DISABLED_MASK);
  }
}
