// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include "CCSDSManager.h"
#include "CCSDSUtils.h"
#include "PusSecondaryHeaders.h"
#include "ccsdspack/c/reassembly.h"
#include "ccsdspack/c/primary_header.h"
#include "ccsdspack/c/stream.h"
#include <algorithm>
#include <limits>
#include <utility>

namespace {
  bool sameSecondaryContract(const ccsds::Packet &lhs,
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

void ccsds::Manager::setSyncPattern(const std::uint32_t syncPattern) { m_syncPattern = syncPattern; }
std::uint32_t ccsds::Manager::getSyncPattern() const { return m_syncPattern; }
void ccsds::Manager::setSyncPatternEnable(const bool enable) { m_syncPattEnable = enable; }
bool ccsds::Manager::getSyncPatternEnable() const { return m_syncPattEnable; }

std::uint16_t ccsds::Manager::packetIdentifier(const Packet &packet) {
  const auto &header = packet.getPrimaryHeader();
  // Header stores only width-validated logical fields; a rejected setter
  // marks its status INVALID without replacing those fields. Preserve
  // identifier binding independently of sequence fields and object status.
  return ccsds_primary_header_packet_id_word(
    header.getVersionNumber(), header.getType(),
    header.getSecondaryHeaderFlag(), header.getAPID());
}

bool ccsds::Manager::hasIdentifierBinding() const {
  return m_templateIsSet || !m_packets.empty();
}

std::uint16_t ccsds::Manager::boundPacketIdentifier() const {
  return m_templateIsSet ? packetIdentifier(m_templatePacket)
                         : packetIdentifier(m_packets.front());
}

ccsds::ResultBool ccsds::Manager::validatePacketIdentifier(const Packet &packet) const {
  if (!hasIdentifierBinding()) return true;
  const auto &bound = m_templateIsSet ? m_templatePacket : m_packets.front();
  RET_IF_ERR_MSG(packetIdentifier(packet) != packetIdentifier(bound),
                 ErrorCode::INVALID_HEADER_DATA,
                 "Packet identifier does not match the Manager-bound stream identifier");
  RET_IF_ERR_MSG(packet.getPacketErrorControlMode() != bound.getPacketErrorControlMode(),
                 ErrorCode::INVALID_DATA,
                 "Packet error-control mode does not match the Manager template");
  RET_IF_ERR_MSG(!sameSecondaryContract(packet, bound),
                 ErrorCode::INVALID_SECONDARY_HEADER_DATA,
                 "Secondary-header type or tailoring does not match the Manager template");
  return true;
}

ccsds::PacketErrorControlMode ccsds::Manager::boundPacketErrorControlMode() const {
  if (m_templateIsSet) return m_templatePacket.getPacketErrorControlMode();
  if (!m_packets.empty()) return m_packets.front().getPacketErrorControlMode();
  return PacketErrorControlMode::CRC16;
}

ccsds::Packet ccsds::Manager::boundParserPacket() const {
  if (m_templateIsSet) return m_templatePacket;
  if (!m_packets.empty()) return m_packets.front();
  Packet packet;
  packet.setPacketErrorControlMode(boundPacketErrorControlMode());
  return packet;
}

void ccsds::Manager::syncSequenceCountFromPacket(const Packet &packet) {
  if (!getAutoSequenceCountEnable()) return;
  const auto next = ccsds_sequence_next(packet.getPrimaryHeader().getSequenceCount());
  m_sequenceCount = (m_sequenceCount & AUTO_SEQUENCE_DISABLED_MASK) | next;
}

ccsds::ResultBool ccsds::Manager::setPacketTemplate(Packet packet) {
  RET_IF_ERR_MSG(m_templateIsSet, ErrorCode::TEMPLATE_SET_FAILURE,
                 "Cannot set Template as it is already set, please clear Manager first");
  RET_IF_ERR_MSG(packet.getPrimaryHeader().getHeaderStatus() == INVALID,
                 ErrorCode::INVALID_HEADER_DATA, "Cannot set an invalid packet template");
  m_templatePacket = std::move(packet);
  m_sequenceCount = (m_sequenceCount & AUTO_SEQUENCE_DISABLED_MASK)
                    | (m_templatePacket.getPrimaryHeader().getSequenceCount() & CCSDS_SEQUENCE_COUNT_MAX);
  m_templatePacket.setUpdatePacketEnable(false);
  m_validator.clear();
  m_validator.setTemplatePacket(m_templatePacket);
  m_validator.configure(true, true, true);
  m_validateEnable = true;
  m_templateIsSet = true;
  return true;
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::Manager::loadTemplateConfigFile(const std::string &configPath) {
  Packet templatePacket;
  FORWARD_RESULT(templatePacket.loadFromConfigFile(configPath));
  return setPacketTemplate(std::move(templatePacket));
}

ccsds::ResultBool ccsds::Manager::loadTemplateConfig(const ccsds::Config &cfg) {
  Packet templatePacket;
  FORWARD_RESULT(templatePacket.loadFromConfig(cfg));
  return setPacketTemplate(std::move(templatePacket));
}
#endif

void ccsds::Manager::setDataFieldSize(const std::uint16_t size) {
  m_templatePacket.setDataFieldSize(size);
}

std::uint16_t ccsds::Manager::getDataFieldSize() const {
  return m_templatePacket.getDataFieldMaximumSize();
}

void ccsds::Manager::setAutoSequenceCountEnable(const bool enable) {
  if (enable) m_sequenceCount &= static_cast<std::uint16_t>(~AUTO_SEQUENCE_DISABLED_MASK);
  else m_sequenceCount |= AUTO_SEQUENCE_DISABLED_MASK;
}

ccsds::ResultBool ccsds::Manager::setSequenceCount(const std::uint16_t count) {
  RET_IF_ERR_MSG(!ccsds_sequence_count_is_representable(count), ErrorCode::INVALID_HEADER_DATA,
                 "Unable to set Manager sequence count above 16383");
  if (m_templateIsSet) FORWARD_RESULT(m_templatePacket.setSequenceCount(count));
  m_sequenceCount = (m_sequenceCount & AUTO_SEQUENCE_DISABLED_MASK) | count;
  return true;
}

ccsds::ResultBool ccsds::Manager::setApplicationData(const std::vector<std::uint8_t> &data) {
  RET_IF_ERR_MSG(data.empty(), ErrorCode::NO_DATA,
                 "Cannot set Application data, Provided data is empty");
  RET_IF_ERR_MSG(!m_templateIsSet, ErrorCode::INVALID_HEADER_DATA,
                 "Cannot set Application data, No template has been set");
  RET_IF_ERR_MSG(m_templatePacket.getPrimaryHeader().getHeaderStatus() == INVALID,
                 ErrorCode::INVALID_HEADER_DATA,
                 "Cannot set Application data using an invalid packet template");

  const auto maxBytesPerPacket = m_templatePacket.getDataFieldMaximumSize();
  RET_IF_ERR_MSG(maxBytesPerPacket == 0U, ErrorCode::INVALID_APPLICATION_DATA,
                 "Cannot segment application data into a zero-sized packet data field");
  std::size_t packetCount{};
  const auto countStatus = ccsds_segmentation_packet_count(
    data.size(), static_cast<std::size_t>(maxBytesPerPacket), &packetCount);
  RET_IF_ERR_MSG(countStatus != CCSDS_STATUS_OK, ErrorCode::INVALID_APPLICATION_DATA,
                 "Cannot plan CCSDS application-data segmentation");

  std::vector<Packet> generated;
  generated.reserve(packetCount);
  const auto startCount = getSequenceCount();
  const bool autoSequence = getAutoSequenceCountEnable();

  for (std::size_t index = 0U; index < packetCount; ++index) {
    ccsds_segment_plan_t plan{};
    const auto planStatus = ccsds_segmentation_plan(
      data.size(), static_cast<std::size_t>(maxBytesPerPacket), index,
      startCount, autoSequence ? 1 : 0, &plan);
    RET_IF_ERR_MSG(planStatus != CCSDS_STATUS_OK, ErrorCode::INVALID_APPLICATION_DATA,
                   "Cannot plan CCSDS application-data segment");

    Packet packet = m_templatePacket;
    const std::vector<std::uint8_t> chunk(
      data.begin() + static_cast<std::ptrdiff_t>(plan.offset),
      data.begin() + static_cast<std::ptrdiff_t>(plan.offset + plan.size));
    packet.setSequenceFlags(static_cast<ESequenceFlag>(plan.sequence_flags));
    FORWARD_RESULT(packet.setSequenceCount(plan.sequence_count));
    FORWARD_RESULT(packet.setApplicationData(chunk));
    packet.setUpdatePacketEnable(m_updateEnable);
    generated.push_back(std::move(packet));
  }

  m_packets = std::move(generated);
  const auto nextCount = ccsds_sequence_after_packets(
    startCount, packetCount, autoSequence ? 1 : 0);
  m_sequenceCount = (m_sequenceCount & AUTO_SEQUENCE_DISABLED_MASK) | nextCount;
  return true;
}

void ccsds::Manager::setAutoUpdateEnable(const bool enable) {
  m_updateEnable = enable;
  for (auto &packet : m_packets) packet.setUpdatePacketEnable(enable);
}

void ccsds::Manager::setAutoValidateEnable(const bool enable) { m_validateEnable = enable; }

ccsds::ResultBuffer ccsds::Manager::getPacketTemplate() {
  return m_templatePacket.serializeSnapshot();
}

ccsds::ResultBuffer ccsds::Manager::getPacketBufferAtIndex(const std::uint16_t index) {
  return getPacketBufferAt(static_cast<std::size_t>(index));
}

ccsds::ResultBuffer ccsds::Manager::getPacketBufferAt(const std::size_t index) {
  RET_IF_ERR_MSG(index >= m_packets.size(), ErrorCode::INVALID_DATA,
                 "Cannot get packet, index is out of bounds");
  // The validation copy must never call a mutating custom-header callback:
  // Packet copies share SecondaryHeaderAbstract through std::shared_ptr.
  auto packet = m_packets[index];
  packet.setUpdatePacketEnable(false);
  if (m_validateEnable) {
    FORWARD_RESULT(packet.update());  // C11 finalization on the local packet only
    RET_IF_ERR_MSG(!m_validator.validateStateless(packet), ErrorCode::VALIDATION_FAILURE,
                   "Validation failure for packet at index " + std::to_string(index));
  }
  return packet.serializeSnapshot();
}

ccsds::ResultBuffer ccsds::Manager::getPacketsBuffer() const {
  const auto prefixSize = ccsds_packet_stream_prefix_size(m_syncPattEnable ? 1 : 0);
  std::size_t totalSize = 0U;
  for (const auto &packet : m_packets) {
    const auto packetSize = packet.getSerializedSize();
    RET_IF_ERR_MSG(packetSize > std::numeric_limits<std::size_t>::max() - prefixSize,
                   ErrorCode::INVALID_DATA,
                   "Cannot serialize packet stream: frame size overflow.");
    const auto frameSize = prefixSize + packetSize;
    RET_IF_ERR_MSG(frameSize > std::numeric_limits<std::size_t>::max() - totalSize,
                   ErrorCode::INVALID_DATA,
                   "Cannot serialize packet stream: total size overflow.");
    totalSize += frameSize;
  }

  std::vector<std::uint8_t> buffer(totalSize);
  std::size_t offset = 0U;
  for (const auto &packet : m_packets) {
    std::size_t prefixWritten = 0U;
    const auto prefixStatus = ccsds_packet_stream_write_prefix(
      m_syncPattEnable ? 1 : 0,
      m_syncPattern,
      buffer.empty() ? nullptr : buffer.data() + offset,
      buffer.size() - offset,
      &prefixWritten);
    RET_IF_ERR_MSG(prefixStatus != CCSDS_STATUS_OK, ErrorCode::INVALID_DATA,
                   "Cannot serialize packet stream synchronization prefix.");
    offset += prefixWritten;

    const auto written = packet.serializeSnapshot(
      buffer.data() + offset, buffer.size() - offset);
    if (!written) return written.error();
    offset += written.value();
  }

  RET_IF_ERR_MSG(offset != buffer.size(), ErrorCode::INVALID_DATA,
                 "Cannot serialize packet stream: unexpected final size.");
  return buffer;
}

ccsds::ResultBuffer ccsds::Manager::getApplicationDataBuffer() {
  RET_IF_ERR_MSG(m_packets.empty(), ErrorCode::NO_DATA,
                 "Cannot get Application data, no packets have been set.");

  std::size_t totalSize = 0U;
  for (const auto &packet : m_packets) {
    const auto view = packet.getDataField().getApplicationDataView();
    RET_IF_ERR_MSG(view.size > std::numeric_limits<std::size_t>::max() - totalSize,
                   ErrorCode::INVALID_DATA,
                   "Cannot reconstruct Application data: total size overflow.");
    totalSize += view.size;
  }

  std::vector<std::uint8_t> data(totalSize);
  ccsds_reassembly_state_t reassembly{};
  ccsds_reassembly_reset(&reassembly, m_validateEnable ? 1 : 0);

  for (std::size_t index = 0U; index < m_packets.size(); ++index) {
    const auto &packet = m_packets[index];
    if (m_validateEnable) {
      RET_IF_ERR_MSG(!m_validator.validateStateless(packet), ErrorCode::VALIDATION_FAILURE,
                     "Validation failure for packet at index " + std::to_string(index));
    }

    const auto &header = packet.getPrimaryHeader();
    const ccsds_primary_header_t coreHeader{
      header.getVersionNumber(),
      header.getType(),
      header.getSecondaryHeaderFlag(),
      header.getAPID(),
      header.getSequenceFlags(),
      header.getSequenceCount(),
      header.getDataLength()
    };
    const auto applicationData = packet.getDataField().getApplicationDataView();
    std::size_t writtenNow = 0U;
    int complete = 0;
    const auto status = ccsds_reassembly_accept(
      &reassembly, &coreHeader, applicationData,
      data.empty() ? nullptr : data.data(), data.size(),
      &writtenNow, &complete);
    (void)writtenNow;
    (void)complete;
    RET_IF_ERR_MSG(status != CCSDS_STATUS_OK, ErrorCode::VALIDATION_FAILURE,
                   "Application-data reassembly failed at packet index "
                   + std::to_string(index));
  }

  RET_IF_ERR_MSG(reassembly.written != data.size(), ErrorCode::INVALID_DATA,
                 "Application-data reassembly produced an unexpected size.");
  return data;
}

ccsds::ResultBuffer ccsds::Manager::getApplicationDataBufferAtIndex(const std::uint16_t index) {
  return getApplicationDataBufferAt(static_cast<std::size_t>(index));
}

ccsds::ResultBuffer ccsds::Manager::getApplicationDataBufferAt(const std::size_t index) {
  RET_IF_ERR_MSG(index >= m_packets.size(), ErrorCode::INVALID_DATA,
                 "Cannot get Application data, index is out of bounds");
  return m_packets[index].getApplicationDataBytes();
}

std::uint16_t ccsds::Manager::getTotalPackets() const {
  const auto total = getTotalPacketsSize();
  return total > static_cast<std::size_t>(UINT16_MAX)
    ? UINT16_MAX : static_cast<std::uint16_t>(total);
}

std::size_t ccsds::Manager::getTotalPacketsSize() const noexcept {
  return m_packets.size();
}
std::vector<ccsds::Packet> ccsds::Manager::getPackets() { return m_packets; }
std::vector<ccsds::Packet> ccsds::Manager::getPackets() const { return m_packets; }

ccsds::ResultBool ccsds::Manager::addPacket(Packet packet) {
  RET_IF_ERR_MSG(packet.getPrimaryHeader().getHeaderStatus() == INVALID,
                 ErrorCode::INVALID_HEADER_DATA,
                 "Cannot add packet with an invalid primary header");
  FORWARD_RESULT(validatePacketIdentifier(packet));
  if (m_validateEnable && !m_updateEnable) {
    auto validator = m_validator;
    if (!m_templateIsSet && m_packets.empty()) validator.configure(true, true, false);
    RET_IF_ERR_MSG(!validator.validate(packet), ErrorCode::VALIDATION_FAILURE,
                   "packet is not valid");
    m_validator = std::move(validator);
  }
  packet.setUpdatePacketEnable(m_updateEnable);
  m_packets.push_back(std::move(packet));
  syncSequenceCountFromPacket(m_packets.back());
  return true;
}

ccsds::ResultBool ccsds::Manager::addPacketFromBuffer(
    const std::vector<std::uint8_t> &packetBuffer) {
  Packet packet = boundParserPacket();
  packet.setPacketErrorControlMode(boundPacketErrorControlMode());
  FORWARD_RESULT(packet.deserialize(packetBuffer));
  return addPacket(std::move(packet));
}

ccsds::ResultBool ccsds::Manager::load(const std::vector<Packet> &packets) {
  Manager staged = *this;
  for (const auto &packet : packets) FORWARD_RESULT(staged.addPacket(packet));
  *this = std::move(staged);
  return true;
}

ccsds::ResultBool ccsds::Manager::load(
    const std::vector<std::uint8_t> &packetsBuffer) {
  RET_IF_ERR_MSG(packetsBuffer.size() < 7U, ErrorCode::INVALID_DATA,
                 "invalid packet buffer size");
  return load(packetsBuffer.data(), packetsBuffer.size());
}

ccsds::ResultBool ccsds::Manager::load(
    const std::uint8_t *data, const std::size_t size) {
  RET_IF_ERR_MSG(data == nullptr, ErrorCode::NULL_POINTER,
                 "Cannot load packet stream, raw buffer pointer is null");
  RET_IF_ERR_MSG(size < 7U, ErrorCode::INVALID_DATA,
                 "invalid packet buffer size");

  Manager staged = *this;
  ccsds_packet_stream_t stream{};
  const auto initStatus = ccsds_packet_stream_init(
    &stream, data, size,
    CCSDS_PACKET_ERROR_CONTROL_NONE,
    nullptr,
    staged.m_syncPattEnable ? 1 : 0,
    staged.m_syncPattern);
  RET_IF_ERR_MSG(initStatus != CCSDS_STATUS_OK,
                 static_cast<ErrorCode>(initStatus),
                 "Cannot initialize CCSDS packet stream.");

  while (ccsds_packet_stream_remaining(&stream) != 0U) {
    ccsds_packet_view_t view{};
    std::size_t frameConsumed = 0U;
    const auto streamStatus =
      ccsds_packet_stream_next(&stream, &view, &frameConsumed);
    (void)frameConsumed;
    RET_IF_ERR_MSG(streamStatus != CCSDS_STATUS_OK,
                   static_cast<ErrorCode>(streamStatus),
                   "Cannot parse next CCSDS packet from stream.");

    Packet packet = staged.boundParserPacket();
    packet.setPacketErrorControlMode(staged.boundPacketErrorControlMode());
    std::size_t consumed{};
    ASSIGN_CP(consumed, packet.deserializeBounded(view.packet.data, view.packet.size));
    RET_IF_ERR_MSG(consumed != view.packet.size, ErrorCode::INVALID_DATA,
                   "Parsed packet size differs from stream framing.");
    FORWARD_RESULT(staged.addPacket(std::move(packet)));
  }

  *this = std::move(staged);
  return true;
}

#ifndef CCSDS_MCU
ccsds::ResultBool ccsds::Manager::read(const std::string &binaryFile) {
  std::vector<std::uint8_t> buffer;
  ASSIGN_CP(buffer, readBinaryFile(binaryFile));
  return load(buffer);
}

ccsds::ResultBool ccsds::Manager::write(const std::string &binaryFile) const {
  std::vector<std::uint8_t> buffer;
  ASSIGN_MV(buffer, getPacketsBuffer());
  return writeBinaryFile(buffer, binaryFile);
}

ccsds::ResultBool ccsds::Manager::readTemplate(const std::string &filename) {
  Packet templatePacket;
  templatePacket.setUpdatePacketEnable(false);
  if (stringEndsWith(filename, ".bin")) {
    std::vector<std::uint8_t> buffer;
    ASSIGN_CP(buffer, readBinaryFile(filename));
    FORWARD_RESULT(templatePacket.deserialize(buffer));
  } else if (stringEndsWith(filename, ".cfg")) {
    FORWARD_RESULT(templatePacket.loadFromConfigFile(filename));
  } else {
    return Error{INVALID_DATA,
                 "Cannot load template, invalid file provided [supported extensions [.bin, .cfg]]"};
  }
  return setPacketTemplate(std::move(templatePacket));
}
#endif

void ccsds::Manager::clear() {
  m_packets.clear();
  m_templateIsSet = false;
  m_templatePacket = {};
  m_sequenceCount &= AUTO_SEQUENCE_DISABLED_MASK;
  m_validator.clear();
}

void ccsds::Manager::clearPackets() {
  m_packets.clear();
  m_sequenceCount &= AUTO_SEQUENCE_DISABLED_MASK;
  m_validator.clear();
  if (m_templateIsSet) {
    m_validator.setTemplatePacket(m_templatePacket);
    m_validator.configure(true, true, true);
  }
}
