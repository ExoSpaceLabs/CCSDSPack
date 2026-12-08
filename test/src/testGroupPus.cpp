// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include "PusSecondaryHeaderFactory.h"
#include "tests.h"
#include <CCSDSPack.h>
#include <ccsdspack/c/cuc.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <vector>

namespace {
  // Exercise the protected CUC tail helpers that remain available to
  // mission-defined TM headers even though built-in PUS-A/C use C11 codecs.
  class TmTailProbe final : public ccsds::pus::TmSecondaryHeader {
  public:
    TmTailProbe(std::uint8_t destinationWidth, bool timed,
                ccsds::time::CucConfiguration cuc, std::uint8_t spare,
                std::uint32_t destination, ccsds::time::CucTime timestamp)
      : TmSecondaryHeader(destinationWidth, timed, cuc, spare,
                          0U, 0U, destination, timestamp) {}
    [[nodiscard]] ccsds::pus::Revision getRevision() const noexcept override {
      return ccsds::pus::Revision::C;
    }
    [[nodiscard]] std::uint16_t getSize() const override { return tmTailSize(); }
    [[nodiscard]] std::vector<std::uint8_t> serialize() const override {
      std::vector<std::uint8_t> output;
      if (!appendTmTail(output)) return {};
      return output;
    }
    [[nodiscard]] ccsds::ResultBool deserialize(
        const std::vector<std::uint8_t> &data) override {
      return parseTmTail(data, 0U);
    }
    ccsds::ResultBool appendTo(std::vector<std::uint8_t> &buffer) const {
      return appendTmTail(buffer);
    }
    ccsds::ResultBool parseAt(const std::vector<std::uint8_t> &bytes,
                              std::size_t offset) {
      return parseTmTail(bytes, offset);
    }
  };

  // Probe only the legacy protected API, not the built-in C11 codecs.
  class TcBodyProbe final : public ccsds::pus::TcSecondaryHeader {
  public:
    TcBodyProbe(std::uint8_t width, std::uint8_t spare, std::uint32_t source)
      : TcSecondaryHeader(width, spare, 0x11U, 0x22U, source, 0U) {}
    [[nodiscard]] ccsds::pus::Revision getRevision() const noexcept override {
      return ccsds::pus::Revision::A;
    }
    [[nodiscard]] std::uint16_t getSize() const override { return tcSize(); }
    [[nodiscard]] std::vector<std::uint8_t> serialize() const override {
      std::vector<std::uint8_t> output{0x10U};
      appendTcBody(output);
      return output;
    }
    [[nodiscard]] ccsds::ResultBool deserialize(
        const std::vector<std::uint8_t> &data) override { return parseTcBody(data, 1U); }
    ccsds::ResultBool parseAt(const std::vector<std::uint8_t> &data, std::size_t offset) {
      return parseTcBody(data, offset);
    }
    void appendTo(std::vector<std::uint8_t> &data) const { appendTcBody(data); }
    using SecondaryHeader::appendIdentifier;
    using SecondaryHeader::readIdentifier;
    using SecondaryHeader::trailingSpareIsZero;
  };

  class ReservedCustomHeader final : public ccsds::SecondaryHeaderAbstract {
  public:
    [[nodiscard]] ccsds::ResultBool deserialize(const std::vector<std::uint8_t> &data) override {
      m_data = data;
      return true;
    }
    void update(ccsds::DataField *) override {}
    [[nodiscard]] std::uint16_t getSize() const override { return 1U; }
    [[nodiscard]] std::vector<std::uint8_t> serialize() const override { return m_data; }
    [[nodiscard]] std::string getType() const override { return "PUS:mission:custom"; }
#ifndef CCSDS_MCU
    ccsds::ResultBool loadFromConfig(const ccsds::Config &) override { return true; }
#endif
  private:
    std::vector<std::uint8_t> m_data{0U};
  };

  ccsds::PrimaryHeader primary(const ccsds::PacketDirection direction) {
    return {0U, ccsds::packetTypeForDirection(direction), 0U, 1U,
            ccsds::UNSEGMENTED, 0U, 0U};
  }

  bool writeTextFile(const std::string &path, const std::string &contents) {
    std::ofstream file(path, std::ios::trunc);
    file << contents;
    return static_cast<bool>(file);
  }

  std::string pusConfig(const ccsds::pus::Revision revision,
                        const ccsds::PacketDirection direction) {
    const bool tc = direction == ccsds::PacketDirection::Telecommand;
    std::ostringstream config;
    config << "ccsds_packet_error_control:string=crc16\n"
           << "data_field_size:int=32\n"
           << "ccsds_version_number:int=0\n"
           << "ccsds_APID:int=42\n"
           << "ccsds_segmented:bool=false\n"
           << "define_secondary_header:bool=true\n"
           << "secondary_header_type:string="
           << ccsds::pus::selector(revision, direction) << '\n'
           << "secondary_header_spare_octets:int=0\n"
           << "pus_service_type:uint=17\n"
           << "pus_service_subtype:uint=1\n";
    if (tc) {
      if (revision == ccsds::pus::Revision::A)
        config << "pus_source_id_octets:int=1\n";
      config << "pus_acknowledgement_flags:uint=9\n"
             << "pus_source_id:uint=0x42\n";
    } else {
      if (revision == ccsds::pus::Revision::A)
        config << "pus_destination_id_octets:int=1\n";
      config << "pus_time_format:string=none\n"
             << "pus_destination_id:uint=0x42\n";
      if (revision == ccsds::pus::Revision::A) {
        config << "pus_a_tm_packet_subcounter_present:bool=true\n"
               << "pus_packet_subcounter:uint=7\n";
      } else {
        config << "pus_message_type_counter:uint=7\n"
               << "pus_time_reference_status:uint=3\n";
      }
    }
    return config.str();
  }
}

// Inline public tailoring validation must not leak implementation macros.
#if defined(CCSDSPACK_DETAIL_CUC_FIELDS) || defined(CCSDSPACK_DETAIL_TIME_FIELDS) \
 || defined(CCSDSPACK_DETAIL_ATC_FIELDS) || defined(CCSDSPACK_DETAIL_ATM_FIELDS) \
 || defined(CCSDSPACK_DETAIL_CTM_FIELDS)
#error "Public PUS headers leak internal initializer macros"
#endif

void testGroupPus(TestManager *tester, const std::string &description) {
  std::cout << "  testGroupPus: " << description << std::endl;

  tester->unitTest("PUS factory resolves canonical selectors to fresh intrinsic identities.", [] {
    struct SelectorCase {
      const char *selector;
      ccsds::pus::Revision revision;
      ccsds::PacketDirection direction;
    };
    constexpr std::array<SelectorCase, 4U> cases{{
      {"PUS:revA:TC", ccsds::pus::Revision::A, ccsds::PacketDirection::Telecommand},
      {"PUS:revA:TM", ccsds::pus::Revision::A, ccsds::PacketDirection::Telemetry},
      {"PUS:revC:TC", ccsds::pus::Revision::C, ccsds::PacketDirection::Telecommand},
      {"PUS:revC:TM", ccsds::pus::Revision::C, ccsds::PacketDirection::Telemetry}
    }};

    ccsds::pus::SecondaryHeaderFactory factory;
    for (const auto &entry : cases) {
      const auto first = factory.create(entry.selector);
      const auto second = factory.create(entry.revision, entry.direction);
      if (!first || !second || first.value() == second.value()) return false;
      const auto *header = static_cast<const ccsds::pus::SecondaryHeader *>(first.value().get());
      if (!header || header->getType() != entry.selector
          || header->getRevision() != entry.revision
          || header->getDirection() != entry.direction) return false;
    }
    return !factory.create("PUS:revB:TC") && !factory.typeIsSupported("PUS:reva:TC");
  });

  tester->unitTest("Concrete PUS classes own revision and direction independently of tailoring.", [] {
    const ccsds::pus::rev_a::TcHeader aTc;
    const ccsds::pus::rev_a::TmHeader aTm;
    const ccsds::pus::rev_c::TcHeader cTc;
    const ccsds::pus::rev_c::TmHeader cTm;
    return aTc.getRevision() == ccsds::pus::Revision::A
           && aTc.getDirection() == ccsds::PacketDirection::Telecommand
           && aTm.getRevision() == ccsds::pus::Revision::A
           && aTm.getDirection() == ccsds::PacketDirection::Telemetry
           && cTc.getRevision() == ccsds::pus::Revision::C
           && cTc.getDirection() == ccsds::PacketDirection::Telecommand
           && cTm.getRevision() == ccsds::pus::Revision::C
           && cTm.getDirection() == ccsds::PacketDirection::Telemetry;
  });

  tester->unitTest("PUS four-bit setters preserve diagnostics and fixed wire bytes on rejection.", [] {
    ccsds::pus::rev_a::TcHeader a;
    ccsds::pus::rev_c::TcHeader c;
    ccsds::pus::rev_c::TmHeader tm;
    if (!a.setAcknowledgementFlags(15U) || !c.setAcknowledgementFlags(15U)
        || !tm.setTimeReferenceStatus(15U)) return false;
    const auto aWire = a.serialize();
    const auto cWire = c.serialize();
    const auto tmWire = tm.serialize();
    if (aWire.empty() || cWire.empty() || tmWire.empty()
        || aWire[0] != 0x1FU || cWire[0] != 0x2FU || tmWire[0] != 0x2FU) return false;
    const auto badA = a.setAcknowledgementFlags(16U);
    const auto badC = c.setAcknowledgementFlags(255U);
    const auto badTm = tm.setTimeReferenceStatus(16U);
    return !badA && !badC && !badTm
        && badA.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
        && badC.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
        && badTm.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
        && badA.error().message() == "PUS acknowledgement flags exceed four bits."
        && badC.error().message() == "PUS acknowledgement flags exceed four bits."
        && badTm.error().message() == "PUS-C time-reference status exceeds four bits."
        && a.serialize() == aWire && c.serialize() == cWire && tm.serialize() == tmWire;
  });

  tester->unitTest("Hosted PUS four-bit config rejects wide values before narrowing.", [] {
    const std::string path{"ccsdspack_pus_a05_wide_field.cfg"};
    for (const auto direction : {ccsds::PacketDirection::Telecommand,
                                 ccsds::PacketDirection::Telemetry}) {
      const bool tc = direction == ccsds::PacketDirection::Telecommand;
      const std::string key = tc ? "pus_acknowledgement_flags" : "pus_time_reference_status";
      auto config = pusConfig(ccsds::pus::Revision::C, direction);
      const auto begin = config.find(key + ":uint=");
      if (begin == std::string::npos) return false;
      const auto end = config.find('\n', begin);
      config.replace(begin, end - begin, key + ":uint=256");
      if (!writeTextFile(path, config)) return false;
      ccsds::Packet packet;
      const auto loaded = packet.loadFromConfigFile(path);
      std::remove(path.c_str());
      if (loaded || loaded.error().code() != ccsds::CONFIG_FILE_ERROR
          || loaded.error().message().find(key) == std::string::npos) return false;
    }
    return true;
  });

  tester->unitTest("Custom header registration rejects the reserved PUS namespace.", [] {
    ccsds::SecondaryHeaderFactory custom;
    return !custom.registerType<ReservedCustomHeader>()
           && ccsds::pus::SecondaryHeaderFactory::isPusSelector("PUS:mission:custom")
           && !ccsds::pus::SecondaryHeaderFactory::isPusSelector("MissionHeader");
  });

  tester->unitTest("PUS-A TC matches the ECSS-E-70-41A field layout with optional tailoring.", [] {
    ccsds::pus::rev_a::TcTailoring tailoring;
    tailoring.sourceIdOctets = 1U;
    tailoring.secondaryHeaderSpareOctets = 1U;
    ccsds::pus::rev_a::TcHeader header(tailoring, 17U, 2U, 0x55U, 0x0AU);
    const std::vector<std::uint8_t> expected{0x1A, 0x11, 0x02, 0x55, 0x00};
    if (header.serialize() != expected) return false;
    ccsds::pus::rev_a::TcHeader decoded(tailoring);
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getAcknowledgementFlags() == 0x0AU
           && decoded.getServiceType() == 17U && decoded.getServiceSubtype() == 2U
           && decoded.getSourceId() == 0x55U;
  });

  tester->unitTest("PUS-A TM tailoring controls subcounter, destination, time, and spare fields.", [] {
    ccsds::pus::rev_a::TmTailoring tailoring;
    tailoring.destinationIdOctets = 1U;
    tailoring.packetSubcounterPresent = true;
    tailoring.timestampPresent = true;
    tailoring.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                     ccsds::time::PFieldMode::Implicit, 4U, 0U};
    tailoring.secondaryHeaderSpareOctets = 1U;
    ccsds::pus::rev_a::TmHeader header(tailoring, 3U, 25U, 0x44U, 0x7EU,
                                      {0x01020304U, 0U});
    const std::vector<std::uint8_t> expected{
      0x10, 0x03, 0x19, 0x44, 0x7E, 0x01, 0x02, 0x03, 0x04, 0x00};
    if (header.serialize() != expected) return false;
    ccsds::pus::rev_a::TmHeader decoded(tailoring);
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getPacketSubcounter() == 0x44U
           && decoded.getDestinationId() == 0x7EU
           && decoded.getTimestamp() == ccsds::time::CucTime{0x01020304U, 0U};
  });

  tester->unitTest("PUS-C TC default tailoring matches the ECSS-E-ST-70-41C field layout.", [] {
    ccsds::pus::rev_c::TcHeader header(17U, 1U, 0x1234U, 0x0FU);
    const std::vector<std::uint8_t> expected{0x2F, 0x11, 0x01, 0x12, 0x34};
    if (header.serialize() != expected || header.getSourceIdOctets() != 2U) return false;
    ccsds::pus::rev_c::TcHeader decoded;
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getSourceId() == 0x1234U
           && decoded.getAcknowledgementFlags() == 0x0FU;
  });

  tester->unitTest("PUS-C TM default tailoring matches the fixed counter and destination layout.", [] {
    ccsds::pus::rev_c::TmHeader header(3U, 25U, 0x1234U, 0xABCDU, 3U);
    const std::vector<std::uint8_t> expected{0x23, 0x03, 0x19, 0x12, 0x34, 0xAB, 0xCD};
    if (header.serialize() != expected || header.getDestinationIdOctets() != 2U) return false;
    ccsds::pus::rev_c::TmHeader decoded;
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getMessageTypeCounter() == 0x1234U
           && decoded.getDestinationId() == 0xABCDU
           && decoded.getTimeReferenceStatus() == 3U;
  });

  tester->unitTest("PUS-C TM timestamp and spare sizes are optional tailoring only.", [] {
    ccsds::pus::rev_c::TmTailoring tailoring;
    tailoring.timestampPresent = true;
    tailoring.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                     ccsds::time::PFieldMode::Implicit, 4U, 0U};
    tailoring.secondaryHeaderSpareOctets = 1U;
    ccsds::pus::rev_c::TmHeader header(tailoring, 5U, 1U, 7U, 0x0102U, 5U,
                                      {0x11223344U, 0U});
    const std::vector<std::uint8_t> expected{
      0x25, 0x05, 0x01, 0x00, 0x07, 0x01, 0x02, 0x11, 0x22, 0x33, 0x44, 0x00};
    if (header.getSize() != expected.size() || header.serialize() != expected) return false;
    ccsds::pus::rev_c::TmHeader decoded(tailoring);
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getTimestamp() == ccsds::time::CucTime{0x11223344U, 0U};
  });

  tester->unitTest("All four PUS adapters commit only after successful checked decoding.", [] {
    using namespace ccsds::pus;
    const ccsds::time::CucConfiguration cfg{
      ccsds::time::Epoch::Ccsds1958Tai, ccsds::time::PFieldMode::Implicit, 4U, 0U};
    rev_a::TcHeader atc(rev_a::TcTailoring{1U, 1U});
    rev_c::TcHeader ctc(rev_c::TcTailoring{1U});
    rev_a::TmHeader atm(rev_a::TmTailoring{1U, true, true, cfg, 1U});
    rev_c::TmHeader ctm(rev_c::TmTailoring{true, cfg, 1U});

    // Independent wire values for both revisions/directions. Failure tests
    // modify service fields as well, so an early partial commit is visible.
    const auto check = [](auto &header, const std::vector<std::uint8_t> &wire,
                          const char *versionError, const char *sizeError,
                          const char *spareError) {
      if (!header.deserialize(wire) || header.serialize() != wire) return false;
      auto bad = wire;
      bad[1] = 0xFEU;
      bad[2] = 0xFDU;
      bad[0] = 0x70U;
      const auto version = header.deserialize(bad);
      if (version || version.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
          || version.error().message() != versionError || header.serialize() != wire)
        return false;
      bad[0] = wire[0];
      bad.back() = 0xA5U;
      const auto spare = header.deserialize(bad);
      if (spare || spare.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
          || spare.error().message() != spareError || header.serialize() != wire)
        return false;
      bad.pop_back();
      const auto size = header.deserialize(bad);
      if (size || size.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
          || size.error().message() != sizeError || header.serialize() != wire)
        return false;
      bad = wire;
      bad[1] = 0xFEU;
      bad[2] = 0xFDU;
      return static_cast<bool>(header.deserialize(bad)) && header.serialize() == bad;
    };

    return check(atc, {0x1AU, 0x11U, 0x02U, 0x55U, 0x00U},
                 "PUS-A TC reserved bit or version is invalid.",
                 "PUS-A TC secondary-header size mismatch.",
                 "PUS TC secondary-header spare octets must be zero.")
        && check(ctc, {0x2FU, 0x11U, 0x01U, 0x12U, 0x34U, 0x00U},
                 "PUS-C TC version is invalid.",
                 "PUS-C TC secondary-header size mismatch.",
                 "PUS TC secondary-header spare octets must be zero.")
        && check(atm, {0x10U, 0x03U, 0x19U, 0x44U, 0x7EU,
                       0x01U, 0x02U, 0x03U, 0x04U, 0x00U},
                 "PUS-A TM reserved bits or version are invalid.",
                 "PUS-A TM secondary-header size mismatch.",
                 "PUS TM secondary-header spare octets must be zero.")
        && check(ctm, {0x25U, 0x05U, 0x01U, 0x00U, 0x07U, 0x01U, 0x02U,
                       0x11U, 0x22U, 0x33U, 0x44U, 0x00U},
                 "PUS-C TM version is invalid.",
                 "PUS-C TM secondary-header size mismatch.",
                 "PUS TM secondary-header spare octets must be zero.");
  });

  tester->unitTest("Installing a directional PUS header synchronizes CCSDS Packet Type.", [] {
    ccsds::Packet packet;
    TEST_VOID(packet.setPrimaryHeader(primary(ccsds::PacketDirection::Telemetry)));
    TEST_VOID(packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TcHeader>()));
    return packet.getDirection() == ccsds::PacketDirection::Telecommand
           && packet.getPrimaryHeader().getType() == 1U
           && packet.getSecondaryHeader()->getDirection() == ccsds::PacketDirection::Telecommand;
  });

  tester->unitTest("Packet serialization rejects later primary-header direction corruption.", [] {
    ccsds::Packet packet;
    TEST_VOID(packet.setPrimaryHeader(primary(ccsds::PacketDirection::Telemetry)));
    TEST_VOID(packet.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(17U, 1U, 0x1234U, 0x09U)));
    TEST_VOID(packet.setApplicationData({1U}));
    TEST_VOID(packet.getPrimaryHeader().setType(0U));
    const auto result = packet.serialize();
    return !result && result.error().code() == ccsds::INVALID_HEADER_DATA;
  });

  tester->unitTest("Packet error control remains independent of PUS tailoring.", [] {
    ccsds::Packet packet;
    TEST_VOID(packet.setPrimaryHeader(primary(ccsds::PacketDirection::Telecommand)));
    TEST_VOID(packet.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(17U, 1U, 0x1234U, 0x09U)));
    TEST_VOID(packet.setApplicationData({1U}));
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    const auto result = packet.serialize();
    return result && packet.getPacketErrorControlMode() == ccsds::PacketErrorControlMode::None
           && packet.getCRCVectorBytes().empty();
  });

  tester->unitTest("Preinstalled PUS header acts as deserialize schema with default tailoring.", [] {
    ccsds::Packet source;
    TEST_VOID(source.setPrimaryHeader(primary(ccsds::PacketDirection::Telecommand)));
    TEST_VOID(source.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(17U, 1U, 0x1234U, 0x09U)));
    TEST_VOID(source.setApplicationData({0x60U, 0x70U}));
    const auto wire = source.serialize();
    if (!wire) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TcHeader>()));
    TEST_VOID(decoded.deserialize(wire.value()));
    const auto header = std::static_pointer_cast<ccsds::pus::rev_c::TcHeader>(
      decoded.getSecondaryHeader());
    return header->getSourceId() == 0x1234U
           && decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0x60U, 0x70U});
  });

  tester->unitTest("Typed PUS deserialize constructs the header schema automatically.", [] {
    ccsds::Packet source;
    TEST_VOID(source.setPrimaryHeader(primary(ccsds::PacketDirection::Telemetry)));
    TEST_VOID(source.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TmHeader>(3U, 25U, 7U, 0x1234U, 2U)));
    TEST_VOID(source.setApplicationData({0xAAU}));
    const auto wire = source.serialize();
    if (!wire) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize<ccsds::pus::rev_c::TmHeader>(wire.value()));
    const auto header = std::static_pointer_cast<ccsds::pus::rev_c::TmHeader>(
      decoded.getSecondaryHeader());
    return header->getMessageTypeCounter() == 7U && header->getDestinationId() == 0x1234U
           && decoded.getDirection() == ccsds::PacketDirection::Telemetry;
  });

  tester->unitTest("Typed PUS deserialize accepts explicit tailoring when needed.", [] {
    ccsds::pus::rev_c::TmTailoring tailoring;
    tailoring.timestampPresent = true;
    tailoring.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                     ccsds::time::PFieldMode::Explicit, 4U, 2U};
    ccsds::Packet source;
    TEST_VOID(source.setPrimaryHeader(primary(ccsds::PacketDirection::Telemetry)));
    TEST_VOID(source.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TmHeader>(
      tailoring, 3U, 25U, 4U, 0x1234U, 2U,
      ccsds::time::CucTime{0x01020304U, 0xA0B0U})));
    TEST_VOID(source.setApplicationData({0xAAU, 0x55U}));
    const auto wire = source.serialize();
    if (!wire) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize<ccsds::pus::rev_c::TmHeader>(wire.value(), tailoring));
    const auto header = std::static_pointer_cast<ccsds::pus::rev_c::TmHeader>(
      decoded.getSecondaryHeader());
    return header->getTimestamp() == ccsds::time::CucTime{0x01020304U, 0xA0B0U};
  });

  tester->unitTest("Canonical selector parsing remains available and bounded.", [] {
    ccsds::Packet source;
    TEST_VOID(source.setPrimaryHeader(primary(ccsds::PacketDirection::Telecommand)));
    TEST_VOID(source.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(17U, 1U, 0x1234U, 0x09U)));
    TEST_VOID(source.setApplicationData({0x60U, 0x70U}));
    const auto packetBytes = serializedPacket(source);
    auto stream = packetBytes;
    stream.insert(stream.end(), {0x99U, 0x88U});

    ccsds::Packet decoded;
    std::size_t consumed{};
    TEST_RET(consumed, decoded.deserializeBounded(stream, "PUS:revC:TC"));
    const auto header = std::static_pointer_cast<ccsds::pus::rev_c::TcHeader>(
      decoded.getSecondaryHeader());
    return consumed == packetBytes.size() && header->getSourceId() == 0x1234U;
  });

  tester->unitTest("PUS structural sizing preserves legacy sizes and checked C11 parity.", [] {
    using namespace ccsds::pus;
    // Independent formula expectations, including unsupported identifier
    // widths, must not be obtained from the production layout helpers.
    for (unsigned w = 0U; w <= 255U; ++w) {
      const auto width = static_cast<std::uint8_t>(w);
      const bool validWidth = w == 0U || w == 1U || w == 2U || w == 4U;
      const rev_a::TcTailoring tc{width, 255U};
      const rev_a::TcHeader atc(tc);
      const ccsds_pus_a_tc_tailoring_t ctc{width, 255U};
      if (atc.getSize() != 258U + w
          || ccsds_pus_a_tc_encoded_size(&ctc) != (validWidth ? 258U + w : 0U)
          || atc.serialize().size() != (validWidth ? 258U + w : 0U))
        return false;
      TcBodyProbe tcProbe(width, 255U, 0U);
      if (tcProbe.getSize() != 258U + w) return false;

      const rev_a::TmTailoring tm{width, true, false, {}, 255U};
      const rev_a::TmHeader atm(tm);
      const ccsds_pus_a_tm_tailoring_t ctm{width, 1U, 0U, {}, 255U};
      if (atm.getSize() != 259U + w
          || ccsds_pus_a_tm_encoded_size(&ctm) != (validWidth ? 259U + w : 0U)
          || atm.serialize().size() != (validWidth ? 259U + w : 0U))
        return false;
      TmTailProbe tmProbe(width, false, {}, 255U, 0U, {});
      if (tmProbe.getSize() != 255U + w) return false;
    }

    for (unsigned coarse = 0U; coarse <= 5U; ++coarse) {
      for (unsigned fine = 0U; fine <= 4U; ++fine) {
        for (unsigned explicitField = 0U; explicitField <= 1U; ++explicitField) {
          const ccsds::time::CucConfiguration cfg{
            ccsds::time::Epoch::Ccsds1958Tai,
            explicitField ? ccsds::time::PFieldMode::Explicit
                          : ccsds::time::PFieldMode::Implicit,
            static_cast<std::uint8_t>(coarse), static_cast<std::uint8_t>(fine)};
          const ccsds_cuc_config_t ccfg{
            CCSDS_CUC_EPOCH_CCSDS_1958_TAI,
            explicitField ? CCSDS_CUC_PFIELD_EXPLICIT : CCSDS_CUC_PFIELD_IMPLICIT,
            static_cast<std::uint8_t>(coarse), static_cast<std::uint8_t>(fine)};
          const bool valid = coarse >= 1U && coarse <= 4U && fine <= 3U;
          const auto timestampSize = coarse + fine + explicitField;
          const rev_a::TmHeader a(rev_a::TmTailoring{4U, true, true, cfg, 255U});
          const rev_c::TmHeader c(rev_c::TmTailoring{true, cfg, 255U});
          const ccsds_pus_a_tm_tailoring_t ca{4U, 1U, 1U, ccfg, 255U};
          const ccsds_pus_c_tm_tailoring_t cc{1U, ccfg, 255U};
          if (a.getSize() != 263U + timestampSize || c.getSize() != 262U + timestampSize
              || ccsds_pus_a_tm_encoded_size(&ca) != (valid ? a.getSize() : 0U)
              || ccsds_pus_c_tm_encoded_size(&cc) != (valid ? c.getSize() : 0U)
              || a.serialize().size() != (valid ? a.getSize() : 0U)
              || c.serialize().size() != (valid ? c.getSize() : 0U))
            return false;
        }
      }
    }
    const rev_c::TcHeader ctc(rev_c::TcTailoring{255U});
    const ccsds_pus_c_tc_tailoring_t ctcLayout{255U};
    const ccsds::time::CucConfiguration disabledNonempty{
      ccsds::time::Epoch::Ccsds1958Tai, ccsds::time::PFieldMode::Explicit, 4U, 3U};
    const rev_c::TmHeader disabled(rev_c::TmTailoring{false, disabledNonempty, 1U});
    return ctc.getSize() == 260U && ctc.serialize().size() == 260U
        && ccsds_pus_c_tc_encoded_size(&ctcLayout) == 260U
        && disabled.getSize() == 8U && disabled.serialize().empty();
  });

  tester->unitTest("Invalid PUS tailoring, reserved bits, time overflow, and spare bytes fail.", [] {
    ccsds::pus::rev_a::TcTailoring invalidA;
    invalidA.sourceIdOctets = 3U;
    ccsds::pus::rev_a::TcHeader invalidHeader(invalidA, 1U, 1U);
    if (!invalidHeader.serialize().empty()) return false;

    ccsds::pus::rev_a::TcTailoring aTailoring;
    aTailoring.sourceIdOctets = 1U;
    ccsds::pus::rev_a::TcHeader aTc(aTailoring);
    if (aTc.deserialize({0x90U, 0U, 0U, 0U})) return false;

    ccsds::pus::rev_c::TmTailoring spareTailoring;
    spareTailoring.secondaryHeaderSpareOctets = 1U;
    ccsds::pus::rev_c::TmHeader cTm(spareTailoring);
    if (cTm.deserialize({0x20U, 1U, 1U, 0U, 0U, 0U, 0U, 1U})) return false;

    ccsds::pus::rev_c::TmTailoring timedTailoring;
    timedTailoring.timestampPresent = true;
    timedTailoring.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                          ccsds::time::PFieldMode::Implicit, 4U, 0U};
    ccsds::pus::rev_c::TmHeader timed(timedTailoring);
    return !timed.setTimestamp({0x100000000ULL, 0U});
  });

  tester->unitTest("PUS-A/C TM setters keep wire/error parity and state after CUC failure.", [] {
    using ccsds::time::CucTime;
    const ccsds::time::CucConfiguration cfg{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 4U, 3U};
    ccsds::pus::rev_a::TmTailoring tailoringA{};
    tailoringA.destinationIdOctets = 1U;
    tailoringA.timestampPresent = true;
    tailoringA.cuc = cfg;
    ccsds::pus::rev_a::TmHeader tmA(
      tailoringA, 0x11U, 1U, 0U, 0x7EU, {0U, 0U});
    ccsds::pus::rev_c::TmTailoring tailoringC{};
    tailoringC.timestampPresent = true;
    tailoringC.cuc = cfg;
    ccsds::pus::rev_c::TmHeader tmC(
      tailoringC, 0x11U, 1U, 0x1234U, 0x5678U, 2U, {0U, 0U});

    const CucTime valid{0x01020304U, 0xA0B0C0U};
    const auto updateA = tmA.setTimestamp(valid);
    const auto updateC = tmC.setTimestamp(valid);
    if (!updateA || !updateC) return false;
    const std::vector<std::uint8_t> expectedA{
      0x10U, 0x11U, 1U, 0x7EU,
      0x1FU, 1U, 2U, 3U, 4U, 0xA0U, 0xB0U, 0xC0U};
    const std::vector<std::uint8_t> expectedC{
      0x22U, 0x11U, 1U, 0x12U, 0x34U, 0x56U, 0x78U,
      0x1FU, 1U, 2U, 3U, 4U, 0xA0U, 0xB0U, 0xC0U};
    if (tmA.serialize() != expectedA || tmC.serialize() != expectedC)
      return false;
    const auto checkInvalid = [&](ccsds::pus::TmSecondaryHeader &header,
                                  const CucTime value, const char *message) {
      const auto oldTimestamp = header.getTimestamp();
      const auto oldWire = header.serialize();
      const auto result = header.setTimestamp(value);
      return !result
          && result.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
          && result.error().message() == message
          && header.getTimestamp() == oldTimestamp
          && header.serialize() == oldWire;
    };
    for (auto *header : {static_cast<ccsds::pus::TmSecondaryHeader *>(&tmA),
                         static_cast<ccsds::pus::TmSecondaryHeader *>(&tmC)}) {
      if (!checkInvalid(*header, CucTime{0x100000000ULL, 0U},
                        "Invalid PUS TM CUC timestamp: CUC coarse time does not fit the configured width.")
          || !checkInvalid(*header, CucTime{0U, 0x1000000ULL},
                        "Invalid PUS TM CUC timestamp: CUC fine time does not fit the configured width."))
        return false;
    }

    auto badA = tailoringA;
    badA.cuc.coarseOctets = 0U;
    ccsds::pus::rev_a::TmHeader invalidA(
      badA, 0x11U, 1U, 0U, 0x7EU, valid);
    const auto badConfigA = invalidA.setTimestamp({1U, 0U});
    if (badConfigA || invalidA.getTimestamp() != valid
        || badConfigA.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
        || badConfigA.error().message() !=
           "Invalid PUS TM CUC timestamp: Basic CUC coarse time requires 1 to 4 octets.")
      return false;
    auto badC = tailoringC;
    badC.cuc.epoch = ccsds::time::Epoch::Unspecified;
    ccsds::pus::rev_c::TmHeader invalidC(
      badC, 0x11U, 1U, 0x1234U, 0x5678U, 2U, valid);
    const auto badConfigC = invalidC.setTimestamp({1U, 0U});
    if (badConfigC || invalidC.getTimestamp() != valid
        || badConfigC.error().message() !=
           "Invalid PUS TM CUC timestamp: CUC requires the CCSDS-1958 or an agency-defined epoch.")
      return false;

    ccsds::pus::rev_a::TmHeader untimedA;
    ccsds::pus::rev_c::TmHeader untimedC;
    for (auto *header : {static_cast<ccsds::pus::TmSecondaryHeader *>(&untimedA),
                         static_cast<ccsds::pus::TmSecondaryHeader *>(&untimedC)}) {
      const auto failed = header->setTimestamp(valid);
      if (failed || failed.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
          || failed.error().message() !=
             "PUS TM timestamp is disabled by the active tailoring."
          || header->getTimestamp() != CucTime{})
        return false;
    }
    return true;
  });

  tester->unitTest("Protected PUS identifier helpers share bounded C11 byte operations.", [] {
    struct Case { std::uint8_t width; std::uint32_t id; std::vector<std::uint8_t> wire; };
    const Case cases[] = {
      {0U, 0U, {}}, {1U, 0xABU, {0xABU}},
      {2U, 0x1234U, {0x12U, 0x34U}},
      {4U, 0x12345678U, {0x12U, 0x34U, 0x56U, 0x78U}}
    };
    for (const auto &item : cases) {
      std::vector<std::uint8_t> output{0xA5U};
      TcBodyProbe::appendIdentifier(output, item.id, item.width);
      auto expected = std::vector<std::uint8_t>{0xA5U};
      expected.insert(expected.end(), item.wire.begin(), item.wire.end());
      if (output != expected
          || TcBodyProbe::readIdentifier(output, 1U, item.width) != item.id)
        return false;
    }
    std::vector<std::uint8_t> output{0xA5U};
    TcBodyProbe::appendIdentifier(output, 1U, 0U);
    TcBodyProbe::appendIdentifier(output, 0x100U, 1U);
    TcBodyProbe::appendIdentifier(output, 1U, 3U);
    TcBodyProbe::appendIdentifier(output, 1U, 255U);
    if (output != std::vector<std::uint8_t>{0xA5U}
        || TcBodyProbe::readIdentifier(output, 0U, 2U) != 0U
        || TcBodyProbe::readIdentifier(output, 0U, 255U) != 0U
        || TcBodyProbe::readIdentifier(output, static_cast<std::size_t>(-1), 1U) != 0U)
      return false;
    TcBodyProbe noSpare(0U, 0U, 0U);
    TcBodyProbe spare(0U, 1U, 0U);
    return noSpare.trailingSpareIsZero({}) && !spare.trailingSpareIsZero({})
        && spare.trailingSpareIsZero({0xA5U, 0U})
        && !spare.trailingSpareIsZero({0xA5U, 1U});
  });

  tester->unitTest("Protected TC body rejects invalid spans and tailoring without partial updates.", [] {
    TcBodyProbe tc(2U, 1U, 0x1234U);
    const std::vector<std::uint8_t> expected{0x10U, 0x11U, 0x22U, 0x12U, 0x34U, 0U};
    if (tc.serialize() != expected) return false;
    const std::vector<std::uint8_t> incoming{0x10U, 0x33U, 0x44U, 0x56U, 0x78U, 0U};
    if (!tc.deserialize(incoming) || tc.getServiceType() != 0x33U
        || tc.getServiceSubtype() != 0x44U || tc.getSourceId() != 0x5678U) return false;
    for (const auto offset : {std::size_t{2U}, incoming.size(), static_cast<std::size_t>(-1)}) {
      const auto failure = tc.parseAt(expected, offset);
      if (failure || failure.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
          || failure.error().message() !=
             "PUS TC secondary-header size does not match its tailoring."
          || tc.serialize() != incoming) return false;
    }
    auto nonzeroSpare = expected;
    nonzeroSpare.back() = 1U;
    const auto failure = tc.deserialize(nonzeroSpare);
    if (failure || failure.error().message() !=
          "PUS TC secondary-header spare octets must be zero."
        || tc.serialize() != incoming) return false;

    TcBodyProbe invalidWidth(3U, 0U, 0U);
    TcBodyProbe overflow(1U, 0U, 0x100U);
    std::vector<std::uint8_t> output{0xA5U};
    invalidWidth.appendTo(output);
    overflow.appendTo(output);
    const auto badWidth = invalidWidth.deserialize({0x10U, 1U, 2U, 3U, 4U, 5U});
    return output == std::vector<std::uint8_t>{0xA5U} && !badWidth
        && badWidth.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
        && invalidWidth.getSourceId() == 0U;
  });

  tester->unitTest("Protected TM tails reject invalid identifiers and preserve empty tails.", [] {
    TmTailProbe empty(0U, false, {}, 0U, 0U, {});
    if (!empty.deserialize({}) || !empty.serialize().empty()) return false;
    TmTailProbe invalidWidth(3U, false, {}, 0U, 0U, {});
    TmTailProbe overflow(1U, false, {}, 0U, 0x100U, {});
    std::vector<std::uint8_t> output{0xA5U};
    const auto badWidth = invalidWidth.appendTo(output);
    const auto badValue = overflow.appendTo(output);
    const auto badDecode = invalidWidth.deserialize({1U, 2U, 3U});
    return !badWidth && !badValue && !badDecode
        && badWidth.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
        && badValue.error().message() == "PUS destination ID does not fit the configured width."
        && badDecode.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
        && invalidWidth.getDestinationId() == 0U
        && output == std::vector<std::uint8_t>{0xA5U};
  });

  tester->unitTest("Protected TM tail helpers decode borrowed CUC and stay transactional.", [] {
    const ccsds::time::CucConfiguration cfg{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 2U, 1U};
    TmTailProbe encoder(1U, true, cfg, 1U, 0x7EU, {0x1234U, 0x56U});
    const std::vector<std::uint8_t> expected{
      0x7EU, 0x15U, 0x12U, 0x34U, 0x56U, 0U};
    if (encoder.serialize() != expected) return false;
    TmTailProbe parser(1U, true, cfg, 1U, 0x11U, {0x22U, 0x33U});
    const auto ok = parser.deserialize(expected);
    if (!ok || parser.getDestinationId() != 0x7EU
        || parser.getTimestamp() != ccsds::time::CucTime{0x1234U, 0x56U})
      return false;
    auto invalid = expected;
    invalid[0] = 0x44U;
    invalid[1] = 0x25U;  // Valid CUC shape, incorrect epoch identification.
    const auto rejected = parser.deserialize(invalid);
    if (rejected || rejected.error().message() !=
          "CUC P-field does not match the configured epoch or widths."
        || parser.getDestinationId() != 0x7EU
        || parser.getTimestamp() != ccsds::time::CucTime{0x1234U, 0x56U})
      return false;
    invalid = expected;
    invalid.back() = 0x01U;
    if (parser.deserialize(invalid) || parser.getDestinationId() != 0x7EU
        || parser.getTimestamp() != ccsds::time::CucTime{0x1234U, 0x56U})
      return false;
    if (parser.parseAt(expected, static_cast<std::size_t>(-1))
        || parser.getDestinationId() != 0x7EU)
      return false;

    const ccsds::time::CucConfiguration narrow{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 1U, 0U};
    TmTailProbe overflow(1U, true, narrow, 0U, 0x7EU, {0x100U, 0U});
    std::vector<std::uint8_t> output{0xA5U, 0x5AU};
    const auto failure = overflow.appendTo(output);
    return !failure
        && failure.error().message() ==
             "CUC coarse time does not fit the configured width."
        && output == std::vector<std::uint8_t>({0xA5U, 0x5AU});
  });

  tester->unitTest("Basic CUC encodes numeric counters with implicit and explicit P-fields.", [] {
    const ccsds::time::CucConfiguration explicitCuc{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 4U, 3U};
    const std::vector<std::uint8_t> expected{
      0x1FU, 0x01U, 0x02U, 0x03U, 0x04U, 0xA0U, 0xB0U, 0xC0U};
    const auto encoded = ccsds::time::serialize({0x01020304U, 0xA0B0C0U}, explicitCuc);
    if (!encoded || encoded.value() != expected) return false;
    const auto decoded = ccsds::time::deserialize(expected, explicitCuc);
    if (!decoded || decoded.value() != ccsds::time::CucTime{0x01020304U, 0xA0B0C0U}) return false;

    const ccsds::time::CucConfiguration implicitCuc{
      ccsds::time::Epoch::AgencyDefined,
      ccsds::time::PFieldMode::Implicit, 2U, 1U};
    const auto implicit = ccsds::time::serialize({0x1234U, 0x80U}, implicitCuc);
    return implicit && implicit.value() == std::vector<std::uint8_t>({0x12U, 0x34U, 0x80U});
  });

  tester->unitTest("Bounded C++ CUC produces fixed CCSDS 301.0 basic vectors.", [] {
    using namespace ccsds::time;
    const CucConfiguration standard{
      Epoch::Ccsds1958Tai, PFieldMode::Explicit, 4U, 3U};
    const CucConfiguration agency{
      Epoch::AgencyDefined, PFieldMode::Explicit, 2U, 1U};
    const CucConfiguration minimum{
      Epoch::Ccsds1958Tai, PFieldMode::Explicit, 1U, 0U};
    struct Case {
      CucConfiguration cfg;
      CucTime value;
      std::vector<std::uint8_t> expected;
    };
    const std::vector<Case> vectors{
      {standard, {0x01020304U, 0xA0B0C0U},
        {0x1FU, 1U, 2U, 3U, 4U, 0xA0U, 0xB0U, 0xC0U}},
      {agency, {0x1234U, 0x80U}, {0x25U, 0x12U, 0x34U, 0x80U}},
      {minimum, {0x7FU, 0U}, {0x10U, 0x7FU}}
    };
    for (const auto &entry : vectors) {
      std::array<std::uint8_t, 8U> bytes{};
      const auto written = serialize(
        entry.value, entry.cfg, bytes.data(), bytes.size());
      if (!written || written.value() != entry.expected.size()
          || !std::equal(entry.expected.begin(), entry.expected.end(),
                         bytes.begin())) return false;
      const auto decoded = deserialize(
        bytes.data(), written.value(), entry.cfg);
      if (!decoded || decoded.value() != entry.value) return false;
    }
    return true;
  });

  tester->unitTest("Bounded C++ CUC matches C11 on all 64 basic layouts.", [] {
    using namespace ccsds::time;
    for (const auto epoch : {Epoch::Ccsds1958Tai, Epoch::AgencyDefined}) {
      for (const auto mode : {PFieldMode::Implicit, PFieldMode::Explicit}) {
        for (std::uint8_t coarse = 1U; coarse <= 4U; ++coarse) {
          for (std::uint8_t fine = 0U; fine <= 3U; ++fine) {
            const CucConfiguration cfg{epoch, mode, coarse, fine};
            const ccsds_cuc_config_t cCfg{
              static_cast<ccsds_cuc_epoch_t>(epoch),
              static_cast<ccsds_cuc_pfield_mode_t>(mode), coarse, fine};
            const auto coarseMax = (UINT64_C(1) << (coarse * 8U)) - 1U;
            const auto fineMax = fine == 0U ? 0U
              : (UINT64_C(1) << (fine * 8U)) - 1U;
            const CucTime val{UINT64_C(0xDEADBEEF) & coarseMax,
                              UINT64_C(0x00AABBCC) & fineMax};
            const ccsds_cuc_time_t cVal{val.coarse, val.fine};
            std::array<std::uint8_t, 8U> rawC{};
            std::array<std::uint8_t, 8U> rawCpp{};
            std::size_t cWritten = 0U;
            if (ccsds_cuc_encode(&cVal, &cCfg, rawC.data(), rawC.size(),
                                 &cWritten) != CCSDS_STATUS_OK) return false;
            const auto cppWritten = serialize(
              val, cfg, rawCpp.data(), rawCpp.size());
            const auto legacy = serialize(val, cfg);
            if (!cppWritten || cppWritten.value() != cWritten
                || !legacy || legacy.value().size() != cWritten
                || !std::equal(rawC.begin(), rawC.begin() + cWritten,
                               rawCpp.begin())
                || !std::equal(rawC.begin(), rawC.begin() + cWritten,
                               legacy.value().begin())) return false;
            const auto decoded = deserialize(rawCpp.data(), cWritten, cfg);
            const auto legacyDecoded = deserialize(legacy.value(), cfg);
            if (!decoded || decoded.value() != val
                || !legacyDecoded || legacyDecoded.value() != val) return false;
          }
        }
      }
    }
    return true;
  });

  tester->unitTest("Bounded CUC rejects invalid output without partial writes.", [] {
    using namespace ccsds::time;
    const CucConfiguration cfg{
      Epoch::Ccsds1958Tai, PFieldMode::Explicit, 1U, 1U};
    std::array<std::uint8_t, 8U> output{};
    output.fill(0xA5U);
    const auto saved = output;
    const auto tooSmall = serialize(
      {0x12U, 0x34U}, cfg, output.data(), 2U);
    const auto nullOut = serialize({0x12U, 0x34U}, cfg, nullptr, 3U);
    const auto overflow = serialize({0x100U, 0U}, cfg, output.data(), output.size());
    const auto fineOverflow = serialize({0U, 0x100U}, cfg, output.data(), output.size());
    auto invalid = cfg;
    invalid.coarseOctets = 0U;
    const auto badConfig = serialize({0U, 0U}, invalid, output.data(), output.size());
    if (tooSmall || nullOut || overflow || fineOverflow || badConfig
        || output != saved
        || tooSmall.error().code() != ccsds::INVALID_DATA
        || nullOut.error().code() != ccsds::NULL_POINTER
        || overflow.error().message() != "CUC coarse time does not fit the configured width."
        || fineOverflow.error().message() != "CUC fine time does not fit the configured width."
        || badConfig.error().message() != "Basic CUC coarse time requires 1 to 4 octets.") {
      return false;
    }
    const std::array<std::uint8_t, 3U> incorrectPfield{0x20U, 0x12U, 0x34U};
    const auto mismatch = deserialize(incorrectPfield.data(), incorrectPfield.size(), cfg);
    const auto badSize = deserialize(incorrectPfield.data(), 2U, cfg);
    const auto nullIn = deserialize(nullptr, 3U, cfg);
    return !mismatch && !badSize && !nullIn
        && mismatch.error().message() == "CUC P-field does not match the configured epoch or widths."
        && badSize.error().message() == "CUC encoded size does not match the configured layout."
        && nullIn.error().code() == ccsds::NULL_POINTER;
  });

  tester->unitTest("C++ CUC encoding delegates all 64 supported layouts to the C11 codec.", [] {
    for (const auto epoch : {ccsds::time::Epoch::Ccsds1958Tai,
                             ccsds::time::Epoch::AgencyDefined}) {
      for (const auto pfield : {ccsds::time::PFieldMode::Implicit,
                                ccsds::time::PFieldMode::Explicit}) {
        for (std::uint8_t coarse = 1U; coarse <= 4U; ++coarse) {
          for (std::uint8_t fine = 0U; fine <= 3U; ++fine) {
            const ccsds::time::CucConfiguration cfg{epoch, pfield, coarse, fine};
            const ccsds_cuc_config_t core{
              static_cast<ccsds_cuc_epoch_t>(epoch),
              static_cast<ccsds_cuc_pfield_mode_t>(pfield), coarse, fine
            };
            const std::uint64_t coarseMax =
              (UINT64_C(1) << (8U * coarse)) - UINT64_C(1);
            const std::uint64_t fineMax =
              fine == 0U ? 0U : ((UINT64_C(1) << (8U * fine)) - UINT64_C(1));
            const ccsds::time::CucTime input{
              UINT64_C(0x01020304) & coarseMax,
              UINT64_C(0x00A0B0C0) & fineMax
            };
            const ccsds_cuc_time_t coreValue{input.coarse, input.fine};
            std::array<std::uint8_t, 8U> coreBytes{};
            std::size_t written = 0U;
            if (ccsds_cuc_encode(&coreValue, &core,
                                 coreBytes.data(), coreBytes.size(),
                                 &written) != CCSDS_STATUS_OK) return false;
            const auto wrapped = ccsds::time::serialize(input, cfg);
            if (!wrapped || wrapped.value().size() != written
                || !std::equal(wrapped.value().begin(), wrapped.value().end(),
                               coreBytes.begin())) return false;
          }
        }
      }
    }
    return true;
  });

  tester->unitTest("C++ CUC encoding preserves the C11 validation error categories.", [] {
    using ccsds::time::CucConfiguration;
    using ccsds::time::CucTime;
    const CucConfiguration valid{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 1U, 1U};
    const auto overflow = ccsds::time::serialize(CucTime{256U, 0U}, valid);
    if (overflow || overflow.error().code() != ccsds::INVALID_DATA
        || overflow.error().message() !=
           "CUC coarse time does not fit the configured width.") return false;
    auto invalid = valid;
    invalid.coarseOctets = 0U;
    const auto rejected = ccsds::time::serialize(CucTime{1U, 0U}, invalid);
    return !rejected && rejected.error().code() == ccsds::INVALID_DATA
      && rejected.error().message() ==
           "Basic CUC coarse time requires 1 to 4 octets.";
  });

  tester->unitTest("PUS TM encoding delegates invalid tailoring to the C11 codecs.", [] {
    ccsds::pus::rev_a::TmTailoring badA{};
    badA.destinationIdOctets = 3U; // C11 PUS-A accepts 0, 1, 2 or 4.
    ccsds::pus::rev_a::TmHeader a(badA);
    if (!a.serialize().empty()) return false;

    ccsds::pus::rev_c::TmTailoring badC{};
    badC.timestampPresent = false;
    badC.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                ccsds::time::PFieldMode::Implicit, 4U, 0U};
    ccsds::pus::rev_c::TmHeader c(badC);
    if (!c.serialize().empty()) return false;

    const ccsds_pus_a_tm_tailoring_t cA{
      3U, 0U, 0U, {}, 0U
    };
    const ccsds_pus_c_tm_tailoring_t cC{
      0U, {CCSDS_CUC_EPOCH_CCSDS_1958_TAI,
           CCSDS_CUC_PFIELD_IMPLICIT, 4U, 0U}, 0U
    };
    return ccsds_pus_a_tm_validate_tailoring(&cA)
             == CCSDS_STATUS_PUS_INVALID_IDENTIFIER_WIDTH
        && ccsds_pus_c_tm_validate_tailoring(&cC)
             == CCSDS_STATUS_PUS_DISABLED_TIME_CONFIG;
  });

  tester->unitTest("PUS C++ identifier setters use C11 field-width rules.", [] {
    ccsds::pus::rev_a::TcTailoring invalidTc{};
    invalidTc.sourceIdOctets = 3U;
    ccsds::pus::rev_a::TcHeader tc(invalidTc);
    if (tc.setSourceId(1U)) return false;

    ccsds::pus::rev_a::TmTailoring invalidTm{};
    invalidTm.destinationIdOctets = 3U;
    ccsds::pus::rev_a::TmHeader tm(invalidTm);
    if (tm.setDestinationId(1U)) return false;

    ccsds::pus::rev_a::TcTailoring valid{};
    valid.sourceIdOctets = 1U;
    ccsds::pus::rev_a::TcHeader fitting(valid);
    return fitting.setSourceId(255U) && !fitting.setSourceId(256U)
        && ccsds_pus_identifier_fits(255U, 1U)
        && !ccsds_pus_identifier_fits(256U, 1U)
        && !ccsds_pus_identifier_fits(1U, 3U);
  });

  tester->unitTest("PUS TM decode maps every reachable C11 tailoring error.", [] {
    const auto checkA = [](const ccsds::pus::rev_a::TmTailoring &tailoring,
                           const ccsds::ErrorCode code, const char *message) {
      ccsds::pus::rev_a::TmHeader header(tailoring);
      // Deliberately malformed size: invalid tailoring must have precedence.
      const auto result = header.deserialize({});
      return !result && result.error().code() == code
          && result.error().message() == message;
    };
    const auto checkC = [](const ccsds::pus::rev_c::TmTailoring &tailoring,
                           const ccsds::ErrorCode code, const char *message) {
      ccsds::pus::rev_c::TmHeader header(tailoring);
      const auto result = header.deserialize({});
      return !result && result.error().code() == code
          && result.error().message() == message;
    };

    ccsds::pus::rev_a::TmTailoring invalidA{};
    invalidA.destinationIdOctets = 3U;
    if (!checkA(invalidA, ccsds::INVALID_SECONDARY_HEADER_DATA,
                "PUS-A TM destination-ID width must be 0, 1, 2, or 4 octets."))
      return false;

    invalidA = {};
    invalidA.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                    ccsds::time::PFieldMode::Implicit, 4U, 0U};
    if (!checkA(invalidA, ccsds::INVALID_SECONDARY_HEADER_DATA,
                "Disabled PUS-A TM time requires an empty CUC configuration."))
      return false;

    ccsds::pus::rev_c::TmTailoring invalidC{};
    invalidC.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                    ccsds::time::PFieldMode::Implicit, 4U, 0U};
    if (!checkC(invalidC, ccsds::INVALID_SECONDARY_HEADER_DATA,
                "Disabled PUS-C TM time requires an empty CUC configuration."))
      return false;

    const auto checkCuc = [&](const ccsds::time::CucConfiguration &config,
                              const char *message) {
      ccsds::pus::rev_a::TmTailoring a{};
      a.timestampPresent = true;
      a.cuc = config;
      ccsds::pus::rev_c::TmTailoring c{};
      c.timestampPresent = true;
      c.cuc = config;
      return checkA(a, ccsds::INVALID_DATA, message)
          && checkC(c, ccsds::INVALID_DATA, message);
    };
    using ccsds::time::Epoch;
    using ccsds::time::PFieldMode;
    return checkCuc({Epoch::Unspecified, PFieldMode::Implicit, 2U, 1U},
                    "CUC requires the CCSDS-1958 or an agency-defined epoch.")
        && checkCuc({Epoch::Ccsds1958Tai, static_cast<PFieldMode>(2U), 2U, 1U},
                    "CUC P-field policy is invalid.")
        && checkCuc({Epoch::Ccsds1958Tai, PFieldMode::Implicit, 0U, 1U},
                    "Basic CUC coarse time requires 1 to 4 octets.")
        && checkCuc({Epoch::Ccsds1958Tai, PFieldMode::Implicit, 5U, 1U},
                    "Basic CUC coarse time requires 1 to 4 octets.")
        && checkCuc({Epoch::Ccsds1958Tai, PFieldMode::Implicit, 2U, 4U},
                    "Basic CUC fine time requires 0 to 3 octets.");
  });

  tester->unitTest("PUS-A/C TM decoders preserve objects after invalid CUC wire data.", [] {
    const ccsds::time::CucConfiguration cuc{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 2U, 1U
    };

    ccsds::pus::rev_a::TmTailoring tailoringA{};
    tailoringA.destinationIdOctets = 1U;
    tailoringA.packetSubcounterPresent = true;
    tailoringA.timestampPresent = true;
    tailoringA.cuc = cuc;
    ccsds::pus::rev_a::TmHeader tmA(tailoringA, 1U, 2U, 3U, 4U, {0x1234U, 0x56U});
    const auto beforeA = tmA.serialize();
    if (beforeA.size() != 9U) return false;
    auto corruptedA = beforeA;
    corruptedA[1] = 0x99U;  // Fields differ to reveal premature mutation.
    corruptedA[3] = 0x88U;
    corruptedA[4] = 0x77U;
    corruptedA[5] = 0x00U;  // Correct explicit CUC P-field is 0x15.
    const auto badA = tmA.deserialize(corruptedA);
    if (badA || badA.error().code() != ccsds::INVALID_DATA
        || badA.error().message() !=
             "CUC P-field does not match the configured epoch or widths."
        || tmA.serialize() != beforeA) return false;

    ccsds::pus::rev_c::TmTailoring tailoringC{};
    tailoringC.timestampPresent = true;
    tailoringC.cuc = cuc;
    ccsds::pus::rev_c::TmHeader tmC(
      tailoringC, 1U, 2U, 0x1234U, 0x5678U, 3U, {0x2345U, 0x67U});
    const auto beforeC = tmC.serialize();
    if (beforeC.size() != 11U) return false;
    auto corruptedC = beforeC;
    corruptedC[0] = 0x2FU;
    corruptedC[1] = 0x99U;
    corruptedC[3] = 0x88U;
    corruptedC[5] = 0x77U;
    corruptedC[7] = 0x00U;  // Invalid explicit CUC P-field.
    const auto badC = tmC.deserialize(corruptedC);
    return !badC && badC.error().code() == ccsds::INVALID_DATA
        && badC.error().message() ==
             "CUC P-field does not match the configured epoch or widths."
        && tmC.serialize() == beforeC;
  });

  tester->unitTest("Owning and borrowed CUC decode retain exact value and error parity.", [] {
    using namespace ccsds::time;
    const CucConfiguration cfg{Epoch::Ccsds1958Tai, PFieldMode::Explicit, 4U, 2U};
    const std::vector<std::vector<std::uint8_t>> inputs{
      {0x1EU, 0x10U, 0x20U, 0x30U, 0x40U, 0x43U, 0x21U},
      {}, {0x1EU}, {0x9EU, 0, 0, 0, 0, 0, 0}, {0x1DU, 0, 0, 0, 0, 0, 0},
      {0x1EU, 0, 0, 0, 0, 0, 0, 0}};
    for (std::size_t i = 0U; i < inputs.size(); ++i) {
      const auto &bytes = inputs[i];
      const auto owning = deserialize(bytes, cfg);
      const auto borrowed = deserialize(bytes.data(), bytes.size(), cfg);
      if (static_cast<bool>(owning) != static_cast<bool>(borrowed)) return false;
      if (i == 0U) {
        if (!owning || owning.value() != CucTime{0x10203040U, 0x4321U}
            || owning.value() != borrowed.value()) return false;
      } else if (owning || owning.error().code() != borrowed.error().code()
                 || owning.error().message() != borrowed.error().message()) return false;
    }
    return true;
  });

  tester->unitTest("CUC rejects mismatched P-fields, invalid widths, and counter overflow.", [] {
    const ccsds::time::CucConfiguration configuration{
      ccsds::time::Epoch::Ccsds1958Tai,
      ccsds::time::PFieldMode::Explicit, 1U, 1U};
    if (ccsds::time::deserialize({0x20U, 0x01U, 0x02U}, configuration)) return false;
    if (ccsds::time::serialize({0x100U, 0U}, configuration)) return false;
    auto invalid = configuration;
    invalid.coarseOctets = 0U;
    return !ccsds::time::validate(invalid);
  });

  tester->unitTest("Configuration infers every PUS revision and direction from its selector.", [] {
    constexpr std::array<std::pair<ccsds::pus::Revision, ccsds::PacketDirection>, 4U> cases{{
      {ccsds::pus::Revision::A, ccsds::PacketDirection::Telecommand},
      {ccsds::pus::Revision::A, ccsds::PacketDirection::Telemetry},
      {ccsds::pus::Revision::C, ccsds::PacketDirection::Telecommand},
      {ccsds::pus::Revision::C, ccsds::PacketDirection::Telemetry}
    }};
    for (std::size_t index = 0U; index < cases.size(); ++index) {
      const auto [revision, direction] = cases[index];
      const auto path = "ccsdspack_pus_tailoring_" + std::to_string(index) + ".cfg";
      if (!writeTextFile(path, pusConfig(revision, direction))) return false;
      ccsds::Packet packet;
      const auto loaded = packet.loadFromConfigFile(path);
      std::remove(path.c_str());
      if (!loaded || !packet.getSecondaryHeader()
          || packet.getSecondaryHeader()->getType() != ccsds::pus::selector(revision, direction)
          || packet.getSecondaryHeader()->getDirection() != direction
          || packet.getDirection() != direction) return false;
    }
    return true;
  });

  tester->unitTest("Hosted PUS configuration preserves wide CUC and identifier diagnostics.", [] {
    using ccsds::pus::Revision;
    using ccsds::PacketDirection;
    const auto path = std::string{"ccsdspack_pus_config_wire_limits.cfg"};
    const auto replace = [](std::string config, const std::string &key,
                            const std::string &line) {
      const auto pos = config.find(key + ":");
      if (pos == std::string::npos) return std::string{};
      const auto end = config.find('\n', pos);
      config.replace(pos, end - pos, line);
      return config;
    };
    auto tm = pusConfig(Revision::C, PacketDirection::Telemetry);
    tm = replace(tm, "pus_time_format", "pus_time_format:string=cuc");
    tm += "pus_time_epoch:string=ccsds-1958-tai\n"
          "pus_time_p_field:string=explicit\n"
          "pus_time_coarse_octets:uint=4\n"
          "pus_time_fine_octets:uint=3\n"
          "pus_time_coarse:uint=4294967295\n"
          "pus_time_fine:uint=16777215\n";
    if (!writeTextFile(path, tm)) return false;
    ccsds::Packet packet;
    const auto loaded = packet.loadFromConfigFile(path);
    std::remove(path.c_str());
    if (!loaded || !packet.getSecondaryHeader()) return false;
    const auto *header = packet.getSecondaryHeader()->asPusHeader()->asTm();
    if (!header || header->getTimestamp() !=
        ccsds::time::CucTime{0xFFFFFFFFULL, 0xFFFFFFULL}) return false;
    const auto original = packet.getSecondaryHeader()->serialize();

    const auto reject = [&](const std::string &config, const std::string &message,
                             const ccsds::ErrorCode code = ccsds::CONFIG_FILE_ERROR) {
      if (!writeTextFile(path, config)) return false;
      const auto failure = packet.loadFromConfigFile(path);
      std::remove(path.c_str());
      return !failure && failure.error().code() == code
          && failure.error().message() == message
          && packet.getSecondaryHeader()->serialize() == original;
    };
    if (!reject(replace(tm, "pus_time_coarse_octets", "pus_time_coarse_octets:uint=260"),
                "Config: Out-of-range uint field: pus_time_coarse_octets")
        || !reject(replace(tm, "pus_time_fine_octets", "pus_time_fine_octets:uint=259"),
                "Config: Out-of-range uint field: pus_time_fine_octets")
        || !reject(replace(tm, "pus_time_coarse_octets", "pus_time_coarse_octets:uint=0"),
                "Config: pus_time_coarse_octets must be 1..4.")
        || !reject(replace(tm, "pus_time_fine_octets", "pus_time_fine_octets:int=-1"),
                "Config: Invalid unsigned field: pus_time_fine_octets")
        || !reject(replace(tm, "pus_time_coarse", "pus_time_coarse:uint=4294967296"),
                "Config: Out-of-range uint field: pus_time_coarse")
        || !reject(replace(tm, "pus_time_fine", "pus_time_fine:uint=16777216"),
                "Config: Out-of-range uint field: pus_time_fine")
        || !reject(replace(tm, "pus_time_coarse_octets", "pus_time_coarse_octets:uint=1"),
                "Invalid PUS TM CUC timestamp: CUC coarse time does not fit the configured width.",
                ccsds::INVALID_SECONDARY_HEADER_DATA))
      return false;
    const auto tc = pusConfig(Revision::A, PacketDirection::Telecommand);
    return reject(replace(tc, "pus_source_id_octets", "pus_source_id_octets:uint=260"),
                  "Config: Out-of-range uint field: pus_source_id_octets")
        && reject(replace(tc, "pus_source_id_octets", "pus_source_id_octets:uint=3"),
                  "Config: pus_source_id_octets must be 0, 1, 2, or 4.")
        && reject(tm + "pus_destination_id_octets:uint=4\n",
                  "Config: PUS-C TM destination ID is fixed at two octets.")
        && reject(tm + "pus_destination_id_octets:uint=258\n",
                  "Config: Out-of-range uint field: pus_destination_id_octets");
  });

  tester->unitTest("Configuration rejects explicit CCSDS direction that contradicts PUS class identity.", [] {
    const std::string path{"ccsdspack_pus_direction_conflict.cfg"};
    auto config = pusConfig(ccsds::pus::Revision::C, ccsds::PacketDirection::Telecommand);
    config += "ccsds_type:bool=false\n";
    if (!writeTextFile(path, config)) return false;
    ccsds::Packet packet;
    const auto loaded = packet.loadFromConfigFile(path);
    std::remove(path.c_str());
    return !loaded && loaded.error().code() == ccsds::CONFIG_FILE_ERROR;
  });

  tester->unitTest("Manager decodes PUS packets using the complete Packet template tailoring.", [] {
    ccsds::pus::rev_c::TmTailoring tailoring;
    tailoring.timestampPresent = true;
    tailoring.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                     ccsds::time::PFieldMode::Explicit, 4U, 2U};
    ccsds::Packet source;
    TEST_VOID(source.setPrimaryHeader(primary(ccsds::PacketDirection::Telemetry)));
    TEST_VOID(source.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TmHeader>(
      tailoring, 3U, 25U, 4U, 0x1234U, 2U,
      ccsds::time::CucTime{0x01020304U, 0xA0B0U})));
    TEST_VOID(source.setApplicationData({0xAAU, 0x55U}));
    const auto bytes = source.serialize();
    if (!bytes) return false;

    ccsds::Manager manager;
    TEST_VOID(manager.setPacketTemplate(source));
    TEST_VOID(manager.load(bytes.value()));
    const auto packets = manager.getPackets();
    if (packets.size() != 1U) return false;
    const auto header = std::static_pointer_cast<const ccsds::pus::rev_c::TmHeader>(
      packets.front().getSecondaryHeader());
    return header->getTimestamp() == ccsds::time::CucTime{0x01020304U, 0xA0B0U}
           && ccsds::pus::sameTailoring(
             *static_cast<const ccsds::pus::SecondaryHeader *>(source.getSecondaryHeader().get()),
             *static_cast<const ccsds::pus::SecondaryHeader *>(packets.front().getSecondaryHeader().get()));
  });
}
