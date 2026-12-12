// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include <CCSDSValidator.h>
#include <CCSDSManager.h>
#include <PusSecondaryHeaders.h>
#include <iostream>
#include <memory>
#include <vector>
#include "tests.h"

namespace {
  ccsds::Packet finalizedPacket(
      const std::uint16_t apid,
      const ccsds::ESequenceFlag flags,
      const std::uint16_t count,
      const std::vector<std::uint8_t> &data = {1, 2, 3},
      const ccsds::PacketErrorControlMode mode = ccsds::PacketErrorControlMode::CRC16,
      const std::uint8_t version = 0U,
      const std::uint8_t type = 0U,
      const std::uint8_t secondaryHeaderFlag = 0U) {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(mode);
    const auto headerResult = packet.setPrimaryHeader(
      ccsds::PrimaryHeader{version, type, secondaryHeaderFlag, apid, flags, count, 0});
    if (!headerResult) return {};
    const auto dataResult = packet.setApplicationData(data);
    if (!dataResult || !packet.serialize()) return {};
    packet.setUpdatePacketEnable(false);
    return packet;
  }

  ccsds::Packet rawPacketWithoutCRC(const std::uint16_t apid,
                                    const ccsds::ESequenceFlag flags,
                                    const std::uint16_t count,
                                    const std::uint16_t dataLength,
                                    const std::vector<std::uint8_t> &data = {1, 2, 3}) {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    if (!packet.setPrimaryHeader(
          ccsds::PrimaryHeader{0, 0, 0, apid, flags, count, dataLength})
        || !packet.setApplicationData(data)) return {};
    packet.setUpdatePacketEnable(false);
    return packet;
  }

  ccsds::Validator validatorWithTemplate(const ccsds::Packet &packet,
                                          const bool coherence = true,
                                          const bool sequence = true) {
    ccsds::Validator validator;
    validator.configure(coherence, sequence, true);
    validator.setTemplatePacket(packet);
    return validator;
  }

  ccsds::Packet pusCTcPacket() {
    ccsds::Packet packet;
    if (!packet.setPrimaryHeader(
          ccsds::PrimaryHeader{0U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U})) return {};
    if (!packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TcHeader>(
          17U, 1U, 0x1234U, 0x09U))) return {};
    if (!packet.setApplicationData({0xAAU})) return {};
    if (!packet.serialize()) return {};
    packet.setUpdatePacketEnable(false);
    return packet;
  }

  class MalformedPusCTcHeader final : public ccsds::pus::TcSecondaryHeader {
  public:
    MalformedPusCTcHeader()
      : TcSecondaryHeader(2U, 1U, 17U, 1U, 0x1234U, 0x09U) {}

    [[nodiscard]] ccsds::pus::Revision getRevision() const noexcept override {
      return ccsds::pus::Revision::C;
    }
    [[nodiscard]] ccsds::ResultBool deserialize(
        const std::vector<std::uint8_t> &data) override {
      (void)data;
      return true;
    }
    [[nodiscard]] std::uint16_t getSize() const override { return tcSize(); }
    [[nodiscard]] std::vector<std::uint8_t> serialize() const override {
      return {0x39U, 17U, 1U, 0x12U, 0x34U, 0xFFU};
    }
  };

  // Deliberately spoofs the legacy classifier without inheriting from PUS.
  // RTTI-free consumers must not turn this hint into a static downcast.
  class SpoofedPusHeader final : public ccsds::SecondaryHeaderAbstract {
  public:
    [[nodiscard]] bool isPusHeader() const override { return true; }
    [[nodiscard]] std::string getType() const override { return "SpoofedCustomHeader"; }
    [[nodiscard]] std::uint16_t getSize() const override { return 1U; }
    [[nodiscard]] std::vector<std::uint8_t> serialize() const override { return {0x5AU}; }
    [[nodiscard]] ccsds::ResultBool deserialize(
        const std::vector<std::uint8_t> &data) override {
      return data.size() == 1U;
    }
    void update(ccsds::DataField *) override {}
#ifndef CCSDS_MCU
    ccsds::ResultBool loadFromConfig(const ccsds::Config &) override { return true; }
#endif
  };
}

void testGroupValidator(TestManager *tester, const std::string &description) {
  std::cout << "  testGroupValidator: " << description << std::endl;

  tester->unitTest("Validator rejects legacy PUS classification spoof without a cast.", [] {
    ccsds::Packet packet;
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<SpoofedPusHeader>()));
    TEST_VOID(packet.setApplicationData({0xAAU}));
    if (!packet.serialize()) return false;

    ccsds::Validator validator;
    validator.configure(true, false, false);
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::PusHeader);
  });

  tester->unitTest("PUS clone rejects subclass identity without unsafe concrete downcast.", [] {
    ccsds::pus::SecondaryHeaderFactory factory;
    MalformedPusCTcHeader subclass;
    const auto cloned = factory.clone(subclass);
    return !cloned && cloned.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA;
  });

  tester->unitTest("PUS factory clones all four final codec identities.", [] {
    ccsds::pus::SecondaryHeaderFactory factory;
    std::vector<std::shared_ptr<ccsds::pus::SecondaryHeader>> originals{
      std::make_shared<ccsds::pus::rev_a::TcHeader>(),
      std::make_shared<ccsds::pus::rev_a::TmHeader>(),
      std::make_shared<ccsds::pus::rev_c::TcHeader>(),
      std::make_shared<ccsds::pus::rev_c::TmHeader>()
    };
    for (const auto &original : originals) {
      const auto clone = factory.clone(*original);
      if (!clone || !clone.value()->asPusHeader()
          || clone.value()->getType() != original->getType()
          || clone.value().get() == original.get()) return false;
    }
    return true;
  });

  tester->unitTest("Validator accepts a non-zero unsegmented sequence count.", [] {
    ccsds::Validator validator;
    validator.configure(true, true, false);
    return validator.validate(finalizedPacket(1, ccsds::UNSEGMENTED, 5)).valid();
  });

  tester->unitTest("Validator accepts first segment sequence count zero.", [] {
    ccsds::Validator validator;
    validator.configure(true, true, false);
    return validator.validate(finalizedPacket(1, ccsds::FIRST_SEGMENT, 0)).valid();
  });

  tester->unitTest("Validator tracks a coherent segmented sequence.", [] {
    const auto first = finalizedPacket(1, ccsds::FIRST_SEGMENT, 10);
    const auto continuing = finalizedPacket(1, ccsds::CONTINUING_SEGMENT, 11);
    const auto last = finalizedPacket(1, ccsds::LAST_SEGMENT, 12);
    ccsds::Validator validator;
    validator.configure(true, true, false);
    return validator.validate(first).valid()
           && validator.validate(continuing).valid()
           && validator.validate(last).valid();
  });

  tester->unitTest("Validator rejects continuation without an open segmented sequence.", [] {
    ccsds::Validator validator;
    validator.configure(true, true, false);
    const auto report = validator.validate(finalizedPacket(1, ccsds::CONTINUING_SEGMENT, 7));
    return !report.valid()
           && report.failed(ccsds::ValidationCode::SequenceFlags)
           && report.passed(ccsds::ValidationCode::SequenceCount);
  });

  tester->unitTest("Validator rejects an unsegmented packet before a segmented sequence is closed.", [] {
    ccsds::Validator validator;
    validator.configure(true, true, false);
    if (!validator.validate(finalizedPacket(1, ccsds::FIRST_SEGMENT, 3)).valid()) return false;
    const auto report = validator.validate(finalizedPacket(1, ccsds::UNSEGMENTED, 4));
    return report.failed(ccsds::ValidationCode::SequenceFlags)
           && report.passed(ccsds::ValidationCode::SequenceCount);
  });

  tester->unitTest("Validator rejects a discontinuous sequence count.", [] {
    ccsds::Validator validator;
    validator.configure(true, true, false);
    if (!validator.validate(finalizedPacket(1, ccsds::UNSEGMENTED, 20)).valid()) return false;
    const auto report = validator.validate(finalizedPacket(1, ccsds::UNSEGMENTED, 22));
    return report.passed(ccsds::ValidationCode::SequenceFlags)
           && report.failed(ccsds::ValidationCode::SequenceCount);
  });

  tester->unitTest("Validator sequence count rolls over modulo 16384.", [] {
    ccsds::Validator validator;
    validator.configure(true, true, false);
    return validator.validate(finalizedPacket(1, ccsds::UNSEGMENTED, 0x3FFFU)).valid()
           && validator.validate(finalizedPacket(1, ccsds::UNSEGMENTED, 0U)).valid();
  });

  tester->unitTest("Validator accepts a packet matching its template identifier.", [] {
    const auto packet = finalizedPacket(0x123, ccsds::UNSEGMENTED, 4,
                                        {1, 2, 3}, ccsds::PacketErrorControlMode::CRC16,
                                        0, 1, 0);
    auto validator = validatorWithTemplate(packet, false, true);
    return validator.validate(packet).valid();
  });

  tester->unitTest("Validator rejects a packet with a different template identifier.", [] {
    const auto templatePacket = finalizedPacket(0x123, ccsds::UNSEGMENTED, 4,
                                                {1, 2, 3}, ccsds::PacketErrorControlMode::CRC16,
                                                0, 1, 0);
    const auto packet = finalizedPacket(0x124, ccsds::UNSEGMENTED, 4,
                                        {1, 2, 3}, ccsds::PacketErrorControlMode::CRC16,
                                        0, 1, 0);
    auto validator = validatorWithTemplate(templatePacket, false, true);
    return validator.validate(packet).failed(ccsds::ValidationCode::PacketIdentifier);
  });

  tester->unitTest("Validator rejects segmented state against an unsegmented template.", [] {
    const auto templatePacket = finalizedPacket(1, ccsds::UNSEGMENTED, 0);
    const auto packet = finalizedPacket(1, ccsds::FIRST_SEGMENT, 1);
    auto validator = validatorWithTemplate(templatePacket, false, true);
    return validator.validate(packet).failed(ccsds::ValidationCode::SegmentationClass);
  });

  tester->unitTest("Validator accepts a packet without packet error control.", [] {
    auto packet = finalizedPacket(1, ccsds::UNSEGMENTED, 9, {1, 2, 3},
                                  ccsds::PacketErrorControlMode::None);
    ccsds::Validator validator;
    validator.configure(true, true, false);
    const auto report = validator.validate(packet);
    return report.valid() && !report.contains(ccsds::ValidationCode::Crc16);
  });

  tester->unitTest("Validator report exposes named checks instead of boolean indices.", [] {
    const auto packet = finalizedPacket(1, ccsds::UNSEGMENTED, 9);
    auto validator = validatorWithTemplate(packet);
    const auto report = validator.validate(packet);
    return report.valid()
           && report.contains(ccsds::ValidationCode::PacketDataLength)
           && report.contains(ccsds::ValidationCode::Crc16)
           && report.contains(ccsds::ValidationCode::PacketIdentifier)
           && report.contains(ccsds::ValidationCode::TemplatePacketErrorControl)
           && report.size() <= ccsds::ValidationReport::Capacity;
  });

  tester->unitTest("Validator isolates a Packet Data Length failure.", [] {
    auto packet = rawPacketWithoutCRC(1, ccsds::UNSEGMENTED, 9, 7);
    auto templatePacket = rawPacketWithoutCRC(1, ccsds::UNSEGMENTED, 9, 2);
    auto validator = validatorWithTemplate(templatePacket);
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::PacketDataLength)
           && report.passed(ccsds::ValidationCode::PacketIdentifier);
  });

  tester->unitTest("Validator uses the Packet's configured CRC16 parameters.", [] {
    ccsds::Packet packet;
    packet.setCrcConfig(0x1021U, 0x0000U, 0x0000U);
    TEST_VOID(packet.setApplicationData({0xAAU, 0x55U}));
    const auto encoded = packet.serialize();
    if (!encoded) return false;

    // This is an independent fixed wire vector from the packet edge suite:
    // default CRC parameters must not be substituted for the configured ones.
    const std::vector<std::uint8_t> expected{
      0x00U, 0x00U, 0xC0U, 0x00U, 0x00U, 0x03U,
      0xAAU, 0x55U, 0x1FU, 0x85U
    };
    if (encoded.value() != expected) return false;

    ccsds::Validator validator;
    validator.configure(true, false, false);
    const auto validReport = validator.validate(packet);
    if (!validReport.valid() || !validReport.passed(ccsds::ValidationCode::Crc16))
      return false;

    ccsds::Packet parsed;
    parsed.setCrcConfig(0x1021U, 0x0000U, 0x0000U);
    TEST_VOID(parsed.deserialize(encoded.value()));
    if (!validator.validate(parsed).passed(ccsds::ValidationCode::Crc16))
      return false;

    // Corruption must still be detected using the same custom configuration.
    TEST_VOID(parsed.setApplicationData({0xAAU, 0x54U}));
    const auto invalidReport = validator.validate(parsed);
    return invalidReport.failed(ccsds::ValidationCode::Crc16);
  });

  tester->unitTest("Validator incremental CRC covers primary, secondary and application spans.", [] {
    ccsds::Packet packet;
    packet.setCrcConfig(0x8005U, 0x1D0FU, 0x5A5AU);
    TEST_VOID(packet.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    auto secondary = std::make_shared<ccsds::pus::rev_c::TcHeader>(
      17U, 1U, 0x1234U, 0x09U);
    TEST_VOID(packet.setSecondaryHeader(secondary));
    TEST_VOID(packet.setApplicationData({0xAAU, 0x55U}));
    const auto encoded = packet.serialize();
    // Independent MSB-first CRC16 vector, including a non-default polynomial,
    // initial value and final XOR. PEC is not included in its own calculation.
    const std::vector<std::uint8_t> expected{
      0x18U, 0x2AU, 0xC0U, 0U, 0U, 8U,
      0x29U, 0x11U, 1U, 0x12U, 0x34U, 0xAAU, 0x55U, 0xA0U, 0x26U
    };
    if (!encoded || encoded.value() != expected) return false;
    packet.setUpdatePacketEnable(false);
    ccsds::Validator validator;
    validator.configure(true, false, false);
    if (!validator.validate(packet).passed(ccsds::ValidationCode::Crc16))
      return false;
    secondary->setServiceSubtype(2U);
    if (!validator.validate(packet).failed(ccsds::ValidationCode::Crc16))
      return false;
    secondary->setServiceSubtype(1U);
    TEST_VOID(packet.setApplicationData({0xAAU, 0x54U}));
    if (!validator.validate(packet).failed(ccsds::ValidationCode::Crc16))
      return false;
    TEST_VOID(packet.setApplicationData({0xAAU, 0x55U}));
    TEST_VOID(packet.setSequenceCount(1U));
    if (!validator.validate(packet).failed(ccsds::ValidationCode::Crc16))
      return false;
    TEST_VOID(packet.setSequenceCount(0U));
    return validator.validate(packet).passed(ccsds::ValidationCode::Crc16);
  });

  tester->unitTest("Validator incremental CRC accepts an empty application span.", [] {
    ccsds::Packet packet;
    packet.setCrcConfig(0x8005U, 0x1D0FU, 0x5A5AU);
    TEST_VOID(packet.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(17U, 1U, 0x1234U, 9U)));
    if (!packet.serialize()) return false;
    ccsds::Validator validator;
    validator.configure(true, false, false);
    return validator.validate(packet).passed(ccsds::ValidationCode::Crc16);
  });

  tester->unitTest("Validator isolates a CRC failure.", [] {
    auto packet = finalizedPacket(1, ccsds::UNSEGMENTED, 9, {1, 2, 3});
    TEST_VOID(packet.setApplicationData({1, 2, 4}));
    auto templatePacket = finalizedPacket(1, ccsds::UNSEGMENTED, 9, {1, 2, 3});
    auto validator = validatorWithTemplate(templatePacket);
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::Crc16)
           && report.passed(ccsds::ValidationCode::PacketDataLength);
  });

  tester->unitTest("Validator compares packet error control separately from secondary-header tailoring.", [] {
    auto templatePacket = rawPacketWithoutCRC(1, ccsds::UNSEGMENTED, 0, 2);
    auto packet = templatePacket;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
    auto validator = validatorWithTemplate(templatePacket, false, false);
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::TemplatePacketErrorControl)
           && report.passed(ccsds::ValidationCode::TemplateSecondaryHeader);
  });

  tester->unitTest("Validator compares PUS tailoring through the template header contract.", [] {
    ccsds::pus::rev_c::TmTailoring timed;
    timed.timestampPresent = true;
    timed.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                 ccsds::time::PFieldMode::Implicit, 4U, 0U};

    ccsds::Packet templatePacket;
    templatePacket.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(templatePacket.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 0U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(templatePacket.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TmHeader>(timed)));

    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 0U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TmHeader>()));

    auto validator = validatorWithTemplate(templatePacket, false, false);
    return validator.validate(packet).failed(ccsds::ValidationCode::TemplateSecondaryHeader);
  });

  tester->unitTest("Manager and Validator agree on secondary-header object contracts.", [] {
    // All candidate packets share the template primary identifier and PEC.
    // Header field values need not match; the type/direction/tailoring must.
    auto bound = pusCTcPacket();
    auto matching = bound;
    TEST_VOID(matching.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(3U, 25U, 0x4321U, 0U)));
    if (!matching.update()) return false;
    ccsds::pus::rev_c::TcTailoring spare{};
    spare.secondaryHeaderSpareOctets = 1U;
    auto differentTailoring = bound;
    TEST_VOID(differentTailoring.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(spare)));
    if (!differentTailoring.update()) return false;
    auto differentRevision = bound;
    TEST_VOID(differentRevision.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_a::TcHeader>()));
    if (!differentRevision.update()) return false;
    auto opaque = bound;
    TEST_VOID(opaque.setSecondaryHeader(std::vector<std::uint8_t>{0x29U, 17U, 1U, 0x12U, 0x34U}));
    if (!opaque.update()) return false;

    const auto check = [](const ccsds::Packet &reference,
                          const ccsds::Packet &candidate, const bool expected) {
      ccsds::Manager manager;
      manager.setAutoValidateEnable(false);
      if (!manager.setPacketTemplate(reference)) return false;
      auto validator = validatorWithTemplate(reference, false, false);
      const auto report = validator.validate(candidate);
      const auto accepted = manager.addPacket(candidate);
      if (static_cast<bool>(accepted) != expected
          || report.passed(ccsds::ValidationCode::TemplateSecondaryHeader) != expected)
        return false;
      return expected
        || (accepted.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
            && accepted.error().message() ==
                 "Secondary-header type or tailoring does not match the Manager template");
    };

    auto noHeader = finalizedPacket(42U, ccsds::UNSEGMENTED, 0U);
    return check(bound, matching, true)
      && check(bound, differentTailoring, false)
      && check(bound, differentRevision, false)
      && check(bound, opaque, false)
      && check(noHeader, noHeader, true)
      && check(opaque, opaque, true);
  });

  tester->unitTest("Validator reports PUS Packet Type mismatch without a profile PEC concept.", [] {
    auto packet = pusCTcPacket();
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.getPrimaryHeader().setType(0U));

    ccsds::Validator validator;
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::SecondaryHeaderDirection)
           && report.failed(ccsds::ValidationCode::PusPacketType)
           && report.passed(ccsds::ValidationCode::PusRevision)
           && report.passed(ccsds::ValidationCode::PusDirection)
           && !report.contains(ccsds::ValidationCode::Crc16);
  });

  tester->unitTest("Validator distinguishes invalid PUS acknowledgement and source-ID fields.", [] {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TcHeader>(
      17U, 1U, 0x10000U, 0x10U)));
    TEST_VOID(packet.setApplicationData({0xAAU}));

    ccsds::Validator validator;
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::PusAcknowledgement)
           && report.failed(ccsds::ValidationCode::PusSourceId)
           && report.failed(ccsds::ValidationCode::PusSecondaryHeaderSize);
  });

  tester->unitTest("Validator distinguishes PUS reserved bits and spare-field failures.", [] {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<MalformedPusCTcHeader>()));
    TEST_VOID(packet.setApplicationData({0xAAU}));

    ccsds::Validator validator;
    const auto report = validator.validate(packet);
    return report.failed(ccsds::ValidationCode::PusReservedBits)
           && report.failed(ccsds::ValidationCode::PusSpareFields);
  });

  tester->unitTest("Validator distinguishes disabled PUS-A TM subcounter state.", [] {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 0U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_a::TmHeader>(
      3U, 25U, 7U, 0U)));
    TEST_VOID(packet.setApplicationData({0xAAU}));

    ccsds::Validator validator;
    return validator.validate(packet).failed(ccsds::ValidationCode::PusPacketSubcounter);
  });

  tester->unitTest("Validator distinguishes an overflowing PUS TM CUC timestamp.", [] {
    ccsds::pus::rev_c::TmTailoring tailoring;
    tailoring.timestampPresent = true;
    tailoring.cuc = {
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Implicit,
      4U,
      0U
    };

    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(
      ccsds::PrimaryHeader{0U, 0U, 0U, 42U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TmHeader>(
      tailoring, 3U, 25U, 1U, 0x1234U, 0U,
      ccsds::time::CucTime{0x100000000ULL, 0U})));
    TEST_VOID(packet.setApplicationData({0xAAU}));

    ccsds::Validator validator;
    return validator.validate(packet).failed(ccsds::ValidationCode::PusTimestamp);
  });
}
