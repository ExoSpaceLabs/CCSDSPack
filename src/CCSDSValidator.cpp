// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include "CCSDSValidator.h"
#include "ccsdspack/c/crc.h"
#include "PusSecondaryHeaders.h"
#include <array>

namespace {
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

  std::uint8_t toCoreDirection(const ccsds::PacketDirection direction) noexcept {
    switch (direction) {
      case ccsds::PacketDirection::Telemetry:
        return CCSDS_PACKET_DIRECTION_TELEMETRY;
      case ccsds::PacketDirection::Telecommand:
        return CCSDS_PACKET_DIRECTION_TELECOMMAND;
      case ccsds::PacketDirection::Unspecified:
        return CCSDS_PACKET_DIRECTION_UNSPECIFIED;
      default:
        return 0xFFU;
    }
  }

  ccsds_cuc_config_t toCoreCuc(const ccsds::time::CucConfiguration &cuc) noexcept {
    return {
      static_cast<ccsds_cuc_epoch_t>(cuc.epoch),
      static_cast<ccsds_cuc_pfield_mode_t>(cuc.pField),
      cuc.coarseOctets,
      cuc.fineOctets
    };
  }

  bool coreTimestampValid(const ccsds::time::CucTime &timestamp,
                          const ccsds::time::CucConfiguration &cuc) noexcept {
    const auto config = toCoreCuc(cuc);
    const ccsds_cuc_time_t value{timestamp.coarse, timestamp.fine};
    std::array<std::uint8_t, 8U> bytes{};
    std::size_t written = 0U;
    return ccsds_cuc_encode(
      &value, &config, bytes.data(), bytes.size(), &written) == CCSDS_STATUS_OK;
  }

  bool coreTailoringValid(const ccsds::pus::SecondaryHeader &header) noexcept {
    if (header.getDirection() == ccsds::PacketDirection::Telecommand) {
      const auto *tc = header.asTc();
      if (!tc) return false;
      if (header.getRevision() == ccsds::pus::Revision::A) {
        const ccsds_pus_a_tc_tailoring_t tailoring{
          tc->getSourceIdOctets(), header.getSecondaryHeaderSpareOctets()
        };
        return ccsds_pus_a_tc_validate_tailoring(&tailoring) == CCSDS_STATUS_OK;
      }
      if (header.getRevision() == ccsds::pus::Revision::C) {
        return ccsds_pus_c_identifier_width_is_valid(tc->getSourceIdOctets()) != 0;
      }
      return false;
    }

    if (header.getDirection() == ccsds::PacketDirection::Telemetry) {
      const auto *tm = header.asTm();
      if (!tm) return false;
      if (header.getRevision() == ccsds::pus::Revision::A) {
        const ccsds_pus_a_tm_tailoring_t tailoring{
          tm->getDestinationIdOctets(),
          static_cast<std::uint8_t>(tm->packetSubcounterPresent() ? 1U : 0U),
          static_cast<std::uint8_t>(tm->timestampPresent() ? 1U : 0U),
          toCoreCuc(tm->getCucConfiguration()),
          header.getSecondaryHeaderSpareOctets()
        };
        return ccsds_pus_a_tm_validate_tailoring(&tailoring) == CCSDS_STATUS_OK;
      }
      if (header.getRevision() == ccsds::pus::Revision::C) {
        if (!ccsds_pus_c_identifier_width_is_valid(tm->getDestinationIdOctets())) return false;
        const ccsds_pus_c_tm_tailoring_t tailoring{
          static_cast<std::uint8_t>(tm->timestampPresent() ? 1U : 0U),
          toCoreCuc(tm->getCucConfiguration()),
          header.getSecondaryHeaderSpareOctets()
        };
        return ccsds_pus_c_tm_validate_tailoring(&tailoring) == CCSDS_STATUS_OK;
      }
    }

    return false;
  }

  bool sameSecondaryContract(const ccsds::Packet &lhs, const ccsds::Packet &rhs) noexcept {
    const auto lhsHeader = lhs.getSecondaryHeader();
    const auto rhsHeader = rhs.getSecondaryHeader();
    if (static_cast<bool>(lhsHeader) != static_cast<bool>(rhsHeader)) return false;
    if (!lhsHeader) return true;
    const auto *lhsPus = lhsHeader->asPusHeader();
    const auto *rhsPus = rhsHeader->asPusHeader();
    if (lhsHeader->getType() != rhsHeader->getType()
        || lhsHeader->getDirection() != rhsHeader->getDirection()
        || static_cast<bool>(lhsPus) != static_cast<bool>(rhsPus)
        || lhsHeader->isPusHeader() != rhsHeader->isPusHeader()) return false;
    if (!lhsPus) return true;
    return ccsds::pus::sameTailoring(*lhsPus, *rhsPus);
  }
}

const char *ccsds::validationCodeName(const ValidationCode code) noexcept {
  return ccsds_validation_code_name(static_cast<ccsds_validation_code_t>(code));
}

void ccsds::Validator::configure(const bool validatePacketCoherence,
                                 const bool validateSequenceCount,
                                 const bool validateAgainstTemplate) {
  m_validatePacketCoherence = validatePacketCoherence;
  m_validateSequenceCount = validateSequenceCount;
  m_validateAgainstTemplate = validateAgainstTemplate;
}

void ccsds::Validator::acceptSequence(const Header &header) noexcept {
  const auto coreHeader = toCoreHeader(header);
  (void)ccsds_sequence_validator_accept(&m_sequenceState, &coreHeader);
}

ccsds::ValidationReport ccsds::Validator::validate(const Packet &packet) {
  m_report = {};
  const auto &header = packet.getPrimaryHeader();
  const auto coreHeader = toCoreHeader(header);
  const bool primaryHeaderValid =
    header.getHeaderStatus() != INVALID
    && ccsds_primary_header_validate(&coreHeader) == CCSDS_STATUS_OK;

  if (!m_validatePacketCoherence) {
    setCheck(ValidationCode::PrimaryHeader, primaryHeaderValid);
    if (!primaryHeaderValid) return m_report;
  } else {
    const auto secondary = packet.getSecondaryHeader();
    bool crcValid{true};
    if (packet.getPacketErrorControlMode() == PacketErrorControlMode::CRC16) {
      // Preserve the serialized header and data-field byte order without
      // materializing either concatenation or copying the application data.
      // An INVALID header previously serialized to an empty vector; the
      // coherence report still rejects it before reporting any CRC result.
      std::array<std::uint8_t, CCSDS_PRIMARY_HEADER_SIZE> headerBytes{};
      const bool headerEncoded = header.getHeaderStatus() != INVALID
        && ccsds_primary_header_encode(&coreHeader, headerBytes.data(),
                                       headerBytes.size()) == CCSDS_STATUS_OK;
      const auto secondaryBytes = packet.getSecondaryHeaderBytes();
      const auto application = packet.getDataField().getApplicationDataView();
      const CRC16Config crcConfig = packet.getCrcConfig();
      auto state = crcConfig.initialValue;
      const auto headerStatus = ccsds_crc16_update(
        &state, headerBytes.data(), headerEncoded ? headerBytes.size() : 0U,
        crcConfig.polynomial);
      const auto secondaryStatus = ccsds_crc16_update(
        &state, secondaryBytes.data(), secondaryBytes.size(), crcConfig.polynomial);
      const auto applicationStatus = ccsds_crc16_update(
        &state, application.data, application.size, crcConfig.polynomial);
      crcValid = headerStatus == CCSDS_STATUS_OK
        && secondaryStatus == CCSDS_STATUS_OK
        && applicationStatus == CCSDS_STATUS_OK
        && static_cast<std::uint16_t>(state ^ crcConfig.finalXorValue) == packet.getCRC();
    }

    const ccsds_packet_coherence_input_t input{
      coreHeader,
      packet.getSerializedSize(),
      static_cast<std::uint8_t>(header.getHeaderStatus() != INVALID),
      static_cast<std::uint8_t>(static_cast<bool>(secondary)),
      secondary ? toCoreDirection(secondary->getDirection())
                : static_cast<std::uint8_t>(CCSDS_PACKET_DIRECTION_UNSPECIFIED),
      static_cast<std::uint8_t>(
        packet.getPacketErrorControlMode() == PacketErrorControlMode::CRC16),
      static_cast<std::uint8_t>(crcValid)
    };
    ccsds_validation_report_t coreReport{};
    ccsds_validation_report_reset(&coreReport);
    const auto coreStatus = ccsds_validate_packet_coherence(
      &input, m_skipSequence ? nullptr : &m_sequenceState,
      (!m_skipSequence && m_validateSequenceCount) ? 1 : 0, &coreReport);
    if (coreStatus != CCSDS_STATUS_OK) {
      setCheck(ValidationCode::PrimaryHeader, false);
      return m_report;
    }
    for (std::size_t i = 0U; i < coreReport.size; ++i) {
      setCheck(
        static_cast<ValidationCode>(coreReport.checks[i].code),
        coreReport.checks[i].passed != 0U);
    }
    if (!m_report.passed(ValidationCode::PrimaryHeader)) return m_report;

    const auto *pusHeader = secondary ? secondary->asPusHeader() : nullptr;
    if (secondary && secondary->isPusHeader() && !pusHeader) {
      setCheck(ValidationCode::PusHeader, false);
      return m_report;
    }
    if (pusHeader) {
      const auto bytes = secondary->serialize();
      ccsds_pus_coherence_input_t pusInput{
        static_cast<std::uint8_t>(pusHeader->getRevision()),
        toCoreDirection(pusHeader->getDirection()),
        header.getType(),
        static_cast<std::uint8_t>(coreTailoringValid(*pusHeader)),
        {
          bytes.empty() ? nullptr : bytes.data(),
          bytes.size()
        },
        secondary->getSize(),
        pusHeader->getSecondaryHeaderSpareOctets(),
        0U,
        0U,
        0U,
        0U,
        0U,
        1U,
        0U,
        0U,
        0U
      };

      if (pusHeader->getDirection() == PacketDirection::Telecommand) {
        const auto *tc = pusHeader->asTc();
        if (!tc) { setCheck(ValidationCode::PusDirection, false); return m_report; }
        pusInput.acknowledgement_flags = tc->getAcknowledgementFlags();
        pusInput.identifier_octets = tc->getSourceIdOctets();
        pusInput.identifier_value = tc->getSourceId();
      } else if (pusHeader->getDirection() == PacketDirection::Telemetry) {
        const auto *tm = pusHeader->asTm();
        if (!tm) { setCheck(ValidationCode::PusDirection, false); return m_report; }
        pusInput.identifier_octets = tm->getDestinationIdOctets();
        pusInput.identifier_value = tm->getDestinationId();
        pusInput.timestamp_present =
          static_cast<std::uint8_t>(tm->timestampPresent() ? 1U : 0U);
        pusInput.timestamp_valid =
          static_cast<std::uint8_t>(
            tm->timestampPresent()
            && coreTimestampValid(tm->getTimestamp(), tm->getCucConfiguration()));
        pusInput.timestamp_zero_when_absent =
          static_cast<std::uint8_t>(tm->getTimestamp() == time::CucTime{});

        if (pusHeader->getRevision() == pus::Revision::A) {
          pusInput.packet_subcounter_present =
            static_cast<std::uint8_t>(tm->packetSubcounterPresent() ? 1U : 0U);
          pusInput.packet_subcounter = tm->getPacketSubcounter();
        } else if (pusHeader->getRevision() == pus::Revision::C) {
          pusInput.time_reference_status = tm->getTimeReferenceStatus();
        }
      }

      ccsds_validation_report_t pusReport{};
      ccsds_validation_report_reset(&pusReport);
      const auto pusStatus = ccsds_validate_pus_coherence(&pusInput, &pusReport);
      if (pusStatus != CCSDS_STATUS_OK) {
        setCheck(ValidationCode::PusHeader, false);
        return m_report;
      }
      for (std::size_t i = 0U; i < pusReport.size; ++i) {
        setCheck(
          static_cast<ValidationCode>(pusReport.checks[i].code),
          pusReport.checks[i].passed != 0U);
      }
    }
  }

  if (m_validateAgainstTemplate) {
    const auto &templateHeader = m_templatePacket.getPrimaryHeader();
    const ccsds_template_coherence_input_t templateInput{
      toCoreHeader(templateHeader),
      static_cast<std::uint8_t>(templateHeader.getHeaderStatus() != INVALID),
      static_cast<std::uint8_t>(
        m_templatePacket.getPacketErrorControlMode() == packet.getPacketErrorControlMode()),
      static_cast<std::uint8_t>(sameSecondaryContract(m_templatePacket, packet))
    };
    ccsds_validation_report_t coreReport{};
    ccsds_validation_report_reset(&coreReport);
    const auto coreStatus = ccsds_validate_template_coherence(
      &coreHeader, &templateInput, &coreReport);
    if (coreStatus != CCSDS_STATUS_OK) {
      setCheck(ValidationCode::PacketIdentifier, false);
      return m_report;
    }
    for (std::size_t i = 0U; i < coreReport.size; ++i) {
      setCheck(
        static_cast<ValidationCode>(coreReport.checks[i].code),
        coreReport.checks[i].passed != 0U);
    }
  }

  const bool sequenceFlagsValid =
    !m_validatePacketCoherence || m_skipSequence
    || m_report.passed(ValidationCode::SequenceFlags);
  const bool sequenceCountValid =
    !m_validatePacketCoherence || m_skipSequence
    || !m_validateSequenceCount
    || m_report.passed(ValidationCode::SequenceCount);

  if (m_validatePacketCoherence && !m_skipSequence && sequenceFlagsValid
      && sequenceCountValid && m_report.valid()) {
    acceptSequence(header);
  }
  return m_report;
}

ccsds::ValidationReport ccsds::Validator::validateStateless(const Packet &packet) const {
  Validator copy = *this;
  copy.m_skipSequence = true;
  return copy.validate(packet);
}

void ccsds::Validator::clear() {
  ccsds_sequence_validator_reset(&m_sequenceState);
  m_report = {};
  m_templatePacket = {};
  m_templatePacket.setUpdatePacketEnable(false);
}
