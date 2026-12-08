// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include <CCSDSValidator.h>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "CCSDSUtils.h"
#include "CCSDSConfig.h"
#include "CCSDSResult.h"
#include "PusSecondaryHeaders.h"
#include "tests.h"

namespace {
  bool writePacketConfig(const std::string &path, const int apid) {
    std::ofstream file(path, std::ios::trunc);
    if (!file) {
      return false;
    }
    file << "ccsds_version_number:int=0\n"
         << "mission_profile:string=generic\n"
         << "ccsds_packet_error_control:string=crc16\n"
         << "ccsds_type:bool=false\n"
         << "ccsds_secondary_header_flag:bool=false\n"
         << "ccsds_APID:int=" << apid << "\n"
         << "ccsds_segmented:bool=false\n";
    if (apid == static_cast<int>(ccsds::IDLE_APID)) {
      file << "application_data:bytes=[0x00]\n";
    }
    return static_cast<bool>(file);
  }

  bool readHexResource(const std::string &name, std::vector<std::uint8_t> &data) {
    std::ifstream file("test_resources/" + name);
    if (!file) {
      return false;
    }

    data.clear();
    std::string token;
    while (file >> token) {
      if (!token.empty() && token.front() == '#') {
        std::string ignored;
        std::getline(file, ignored);
        continue;
      }

      unsigned int value{};
      std::istringstream parser(token);
      if (!(parser >> std::hex >> value) || value > 0xFFU) {
        return false;
      }
      char extra{};
      if (parser >> extra) {
        return false;
      }
      data.push_back(static_cast<std::uint8_t>(value));
    }
    return !data.empty();
  }
}

void testGroupEdgeCases(TestManager *tester, const std::string &description) {
  std::cout << "  testGroupEdgeCases: " << description << std::endl;

  tester->unitTest("Large application data check (approx 1KB)", []() {
    ccsds::Packet pkt;
    pkt.setUpdatePacketEnable(true);
    std::vector<uint8_t> largeData(1024, 0x5A);
    TEST_VOID(pkt.setApplicationData(largeData));

    auto buffer = serializedPacket(pkt);
    if (buffer.size() < 1024 + 6 + 2) return false;

    ccsds::Packet pktDec;
    TEST_VOID(pktDec.deserialize(buffer));

    auto decData = pktDec.getApplicationDataBytes();
    return decData == largeData;
  });

  tester->unitTest("Deserialization of too short data", []() {
    ccsds::Packet pkt;
    std::vector<uint8_t> shortData = {0x00, 0x01, 0x02, 0x03, 0x04};
    auto res = pkt.deserialize(shortData);
    return !res;
  });

  tester->unitTest("Header setter diagnostics are mapped from C11 field reasons.", [] {
    using ccsds::PrimaryHeader;
    ccsds::Header header;
    const PrimaryHeader valid{0U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 123U, 4U};
    TEST_VOID(header.setData(valid));
    const std::uint64_t before = header.getFullHeader();

    const PrimaryHeader candidates[] = {
      {8U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 123U, 4U},
      {0U, 2U, 0U, 42U, ccsds::UNSEGMENTED, 123U, 4U},
      {0U, 1U, 2U, 42U, ccsds::UNSEGMENTED, 123U, 4U},
      {0U, 1U, 0U, 2048U, ccsds::UNSEGMENTED, 123U, 4U},
      {0U, 1U, 0U, 42U, 4U, 123U, 4U},
      {0U, 1U, 0U, 42U, ccsds::UNSEGMENTED, 16384U, 4U}
    };
    const char *messages[] = {
      "Invalid version number, value > 7",
      "Invalid type, value > 1",
      "Invalid secondary header flag, value > 1",
      "Invalid APID, value > 2047",
      "Invalid sequence flag, value > 3",
      "Invalid sequence count, value > 16383"
    };
    for (std::size_t i = 0U; i < 6U; ++i) {
      const auto result = header.setData(candidates[i]);
      if (result || result.error().code() != ccsds::INVALID_HEADER_DATA
          || result.error().message() != messages[i]
          || header.getHeaderStatus() != ccsds::INVALID
          || !header.serialize().empty()) return false;
      if (header.getAPID() != 42U || header.getSequenceCount() != 123U)
        return false;
      TEST_VOID(header.setData(valid));
      if (header.getFullHeader() != before) return false;
    }

    const auto invalid = header.setSequenceCount(16384U);
    if (invalid || invalid.error().message()
          != "Invalid sequence count, value > 16383") return false;
    TEST_VOID(header.setAPID(2047U));  // A valid checked setter restores state.
    return header.getHeaderStatus() == ccsds::IDLE
        && header.getSequenceCount() == 123U
        && header.serialize().size() == 6U;
  });

  tester->unitTest("APID range and header status are handled explicitly", []() {
    ccsds::Header header;
    for (const std::uint16_t apid : {0U, 255U, 256U, 2046U}) {
      TEST_VOID(header.setAPID(apid));
      if (header.getAPID() != apid || header.getHeaderStatus() != ccsds::NORMAL) {
        return false;
      }
    }

    TEST_VOID(header.setAPID(ccsds::IDLE_APID));
    if (header.getHeaderStatus() != ccsds::IDLE || header.serialize().size() != 6U) {
      return false;
    }

    const auto invalid = header.setAPID(ccsds::IDLE_APID + 1U);
    if (invalid || header.getHeaderStatus() != ccsds::INVALID || !header.serialize().empty()) {
      return false;
    }

    TEST_VOID(header.setAPID(256U));
    return header.getHeaderStatus() == ccsds::NORMAL && header.serialize().size() == 6U;
  });

  tester->unitTest("Packet direction maps retain constexpr and legacy raw-value semantics.", [] {
    static_assert(ccsds::packetTypeForDirection(ccsds::PacketDirection::Telecommand) == 1U);
    static_assert(ccsds::packetTypeForDirection(ccsds::PacketDirection::Telemetry) == 0U);
    static_assert(ccsds::directionForPacketType(0U) == ccsds::PacketDirection::Telemetry);
    for (unsigned i = 0U; i <= 255U; ++i) {
      const auto raw = static_cast<std::uint8_t>(i);
      if (ccsds::packetTypeForDirection(static_cast<ccsds::PacketDirection>(raw))
            != (i == 2U ? 1U : 0U)
          || static_cast<unsigned>(ccsds::directionForPacketType(raw))
            != (i == 0U ? 1U : 2U))
        return false;
    }
    return true;
  });

  tester->unitTest("Sequence count range rejection preserves Packet and Manager state.", [] {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(ccsds::PrimaryHeader{
      0U, 0U, 0U, 1U, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(packet.setApplicationData(std::vector<std::uint8_t>{0xA5U}));
    TEST_VOID(packet.setSequenceCount(16383U));
    const std::vector<std::uint8_t> expected{0U, 1U, 0xFFU, 0xFFU, 0U, 0U, 0xA5U};
    const auto before = packet.serialize();
    if (!before || before.value() != expected) return false;
    for (const std::uint16_t invalid : {std::uint16_t{16384U}, std::uint16_t{65535U}}) {
      const auto bad = packet.setSequenceCount(invalid);
      if (bad || bad.error().code() != ccsds::INVALID_HEADER_DATA
          || bad.error().message() != "Unable to set sequence count above 16383"
          || packet.getPrimaryHeader().getHeaderStatus() != ccsds::NORMAL
          || packet.getPrimaryHeader().getSequenceCount() != 16383U
          || packet.getPacketErrorControlMode() != ccsds::PacketErrorControlMode::None)
        return false;
      const auto after = packet.serialize();
      if (!after || after.value() != expected) return false;
    }
    ccsds::Manager manager;
    manager.setAutoSequenceCountEnable(false);
    TEST_VOID(manager.setSequenceCount(16383U));
    const auto noTemplate = manager.setSequenceCount(16384U);
    if (noTemplate || noTemplate.error().code() != ccsds::INVALID_HEADER_DATA
        || noTemplate.error().message() != "Unable to set Manager sequence count above 16383"
        || manager.getSequenceCount() != 16383U || manager.getAutoSequenceCountEnable())
      return false;
    TEST_VOID(manager.setPacketTemplate(packet));
    const auto bad = manager.setSequenceCount(65535U);
    if (bad || bad.error().code() != ccsds::INVALID_HEADER_DATA
        || bad.error().message() != "Unable to set Manager sequence count above 16383"
        || manager.getSequenceCount() != 16383U || manager.getAutoSequenceCountEnable())
      return false;
    const auto templateWire = manager.getPacketTemplate();
    if (!templateWire || templateWire.value() != expected) return false;
    TEST_VOID(manager.setSequenceCount(0U));
    return manager.getSequenceCount() == 0U && !manager.getAutoSequenceCountEnable();
  });

  tester->unitTest("Primary-header word packing retains fixed wire bytes and Manager binding.", [] {
    ccsds::Header header;
    TEST_VOID(header.setData(ccsds::PrimaryHeader{
      7U, 1U, 1U, 2047U, ccsds::UNSEGMENTED, 16383U, 0x1234U}));
    const std::vector<std::uint8_t> expected{0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x12U, 0x34U};
    if (header.serialize() != expected || header.getFullHeader() != UINT64_C(0xFFFFFFFF1234))
      return false;
    const auto bad = header.setSequenceCount(16384U);
    if (bad || header.getHeaderStatus() != ccsds::INVALID
        || !header.serialize().empty() || header.getFullHeader() != 0U) return false;
    TEST_VOID(header.setSequenceCount(16383U));
    if (header.serialize() != expected) return false;

    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setPrimaryHeader(ccsds::PrimaryHeader{
      0U, 0U, 0U, 0x123U, ccsds::UNSEGMENTED, 4U, 0U}));
    TEST_VOID(packet.setApplicationData(std::vector<std::uint8_t>{0xA5U}));
    ccsds::Manager manager;
    TEST_VOID(manager.setPacketTemplate(packet));
    manager.setAutoValidateEnable(false);
    TEST_VOID(manager.addPacket(packet));

    // Isolate each identifier field, with general packet validation disabled.
    const ccsds::PrimaryHeader different[] = {
      {1U, 0U, 0U, 0x123U, ccsds::UNSEGMENTED, 4U, 0U},
      {0U, 1U, 0U, 0x123U, ccsds::UNSEGMENTED, 4U, 0U},
      {0U, 0U, 1U, 0x123U, ccsds::UNSEGMENTED, 4U, 0U},
      {0U, 0U, 0U, 0x124U, ccsds::UNSEGMENTED, 4U, 0U}
    };
    for (const auto &fields : different) {
      auto candidate = packet;
      TEST_VOID(candidate.setPrimaryHeader(fields));
      const auto rejected = manager.addPacket(candidate);
      if (rejected || rejected.error().code() != ccsds::INVALID_HEADER_DATA
          || rejected.error().message() !=
            "Packet identifier does not match the Manager-bound stream identifier"
          || manager.getTotalPacketsSize() != 1U) return false;
    }
    // Sequence fields and data length are not part of the bound identifier.
    TEST_VOID(packet.setPrimaryHeader(ccsds::PrimaryHeader{
      0U, 0U, 0U, 0x123U, ccsds::FIRST_SEGMENT, 16383U, 9U}));
    TEST_VOID(manager.addPacket(packet));
    return manager.getTotalPacketsSize() == 2U;
  });

  tester->unitTest("Packed primary header derives idle APID status", []() {
    ccsds::Header header;
    TEST_VOID(header.setData(static_cast<std::uint64_t>(ccsds::IDLE_APID) << 32));
    return header.getAPID() == ccsds::IDLE_APID
           && header.getHeaderStatus() == ccsds::IDLE
           && header.serialize().size() == 6U;
  });

  tester->unitTest("Invalid PrimaryHeader assignment cannot be serialized", []() {
    ccsds::Packet packet;
    const auto result = packet.setPrimaryHeader(ccsds::PrimaryHeader{
      0, 0, 0, static_cast<std::uint16_t>(ccsds::IDLE_APID + 1U),
      ccsds::UNSEGMENTED, 0, 0
    });
    const auto serialized = packet.serialize();
    return !result && !serialized
           && serialized.error().code() == ccsds::INVALID_HEADER_DATA
           && packet.getPrimaryHeaderBytes().empty();
  });

  tester->unitTest("Packet profile preflight preserves version and Idle Packet diagnostics.", [] {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
    TEST_VOID(packet.setPrimaryHeader(ccsds::PrimaryHeader{
      1U, 0U, 1U, ccsds::IDLE_APID, ccsds::UNSEGMENTED, 0U, 0U}));
    const auto version = packet.update();
    if (version || version.error().code() != ccsds::INVALID_HEADER_DATA
        || version.error().message() !=
            "Cannot serialize packet: unsupported CCSDS packet version.") return false;
    TEST_VOID(packet.getPrimaryHeader().setVersionNumber(0U));
    const auto flag = packet.update();
    if (flag || flag.error().code() != ccsds::INVALID_HEADER_DATA
        || flag.error().message() !=
            "Cannot serialize Idle Packet: secondary-header flag must be zero.") return false;
    TEST_VOID(packet.getPrimaryHeader().setSecondaryHeaderFlag(0U));
    const auto missing = packet.update();
    if (missing || missing.error().code() != ccsds::INVALID_DATA
        || missing.error().message() !=
            "Cannot serialize Idle Packet without mission-defined idle user data.") return false;

    TEST_VOID(packet.setSecondaryHeader(std::make_shared<ccsds::pus::rev_c::TcHeader>()));
    TEST_VOID(packet.getPrimaryHeader().setSecondaryHeaderFlag(0U));
    const auto object = packet.update();
    if (object || object.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
        || object.error().message() !=
            "Cannot serialize Idle Packet with a secondary header.") return false;

    ccsds::Packet valid;
    valid.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(valid.setPrimaryHeader(ccsds::PrimaryHeader{
      0U, 0U, 0U, ccsds::IDLE_APID, ccsds::UNSEGMENTED, 0U, 0U}));
    TEST_VOID(valid.setApplicationData(std::vector<std::uint8_t>{0xA5U}));
    const auto wire = valid.serialize();
    return wire && wire.value() == std::vector<std::uint8_t>{
      0x07U, 0xFFU, 0xC0U, 0x00U, 0U, 0U, 0xA5U};
  });

  tester->unitTest("Configuration supports the complete APID range and rejects overflow", []() {
    const std::vector<int> validAPIDs{0, 255, 256, 2046, 2047};
    for (const auto apid : validAPIDs) {
      const std::string path = "ccsdspack_apid_" + std::to_string(apid) + ".cfg";
      if (!writePacketConfig(path, apid)) {
        return false;
      }
      ccsds::Packet packet;
      const auto result = packet.loadFromConfigFile(path);
      std::remove(path.c_str());
      if (!result || packet.getPrimaryHeader().getAPID() != static_cast<std::uint16_t>(apid)) {
        return false;
      }
      const auto expectedStatus = apid == 2047 ? ccsds::IDLE : ccsds::NORMAL;
      if (packet.getPrimaryHeader().getHeaderStatus() != expectedStatus) {
        return false;
      }
    }

    for (const auto apid : {-1, 2048, 65536}) {
      const std::string path = "ccsdspack_invalid_apid_" + std::to_string(apid) + ".cfg";
      if (!writePacketConfig(path, apid)) {
        return false;
      }
      ccsds::Packet packet;
      const auto result = packet.loadFromConfigFile(path);
      std::remove(path.c_str());
      if (result) {
        return false;
      }
    }
    return true;
  });

  tester->unitTest("Configuration rejects invalid boolean spelling", []() {
    const std::string path{"ccsdspack_invalid_bool.cfg"};
    std::ofstream file(path, std::ios::trunc);
    file << "enabled:bool=truthy\n";
    file.close();
    ccsds::Config config;
    const auto result = config.load(path);
    std::remove(path.c_str());
    return !result && result.error().code() == ccsds::CONFIG_FILE_ERROR;
  });

  tester->unitTest("Packet error control defaults to CRC16", []() {
    ccsds::Packet packet;
    if (packet.getPacketErrorControlMode() != ccsds::PacketErrorControlMode::CRC16) return false;
    if (packet.getPacketErrorControlSize() != 2) return false;

    TEST_VOID(packet.setApplicationData({0xAA, 0x55}));
    const auto serialized = serializedPacket(packet);
    return serialized.size() == 10 && packet.getFullPacketLength() == 10;
  });

  tester->unitTest("Packet error control can be disabled", []() {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setApplicationData({0xAA, 0x55}));

    const auto serialized = serializedPacket(packet);
    if (serialized.size() != 8) return false;
    if (packet.getFullPacketLength() != 8) return false;
    if (!packet.getCRCVectorBytes().empty()) return false;
    if (packet.getCRC() != 0) return false;

    ccsds::Packet decoded;
    decoded.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(decoded.deserialize(serialized));
    return decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0xAA, 0x55});
  });

  tester->unitTest("CRC16 mode still strips the received error control field", []() {
    ccsds::Packet packet;
    TEST_VOID(packet.setApplicationData({0x10, 0x20, 0x30}));
    const auto serialized = serializedPacket(packet);

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize(serialized));
    if (decoded.getPacketErrorControlMode() != ccsds::PacketErrorControlMode::CRC16) return false;
    return decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0x10, 0x20, 0x30});
  });

  tester->unitTest("Packet Data Length and CRC16 match independent reference vector", []() {
    ccsds::Packet packet;
    TEST_VOID(packet.setApplicationData({0xAA, 0x55}));

    const std::vector<std::uint8_t> expected{
      0x00, 0x00, 0xC0, 0x00, 0x00, 0x03, 0xAA, 0x55, 0x2E, 0xBB
    };

    const auto serialized = serializedPacket(packet);
    return serialized == expected && packet.getPrimaryHeader().getDataLength() == 3U;
  });

  tester->unitTest("Packet serializes directly into caller-owned storage", []() {
    ccsds::Packet packet;
    TEST_VOID(packet.setApplicationData({0xAA, 0x55}));

    const std::vector<std::uint8_t> expected{
      0x00, 0x00, 0xC0, 0x00, 0x00, 0x03, 0xAA, 0x55, 0x2E, 0xBB
    };
    std::vector<std::uint8_t> output(expected.size(), 0U);
    const auto written = packet.serialize(output.data(), output.size());
    if (!written || written.value() != expected.size() || output != expected) {
      return false;
    }

    ccsds::Packet fresh;
    TEST_VOID(fresh.setApplicationData({0xAA, 0x55}));
    std::vector<std::uint8_t> small(expected.size() - 1U, 0U);
    const auto tooSmall = fresh.serialize(small.data(), small.size());
    if (tooSmall || tooSmall.error().code() != ccsds::INVALID_DATA
        || fresh.getPrimaryHeader().getDataLength() != 0U) {
      return false;
    }

    const auto nullOutput = fresh.serialize(nullptr, expected.size());
    return !nullOutput && nullOutput.error().code() == ccsds::NULL_POINTER
           && fresh.getPrimaryHeader().getDataLength() == 0U;
  });

  tester->unitTest("Packet Data Length excludes absent packet error control", []() {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setApplicationData({0xAA, 0x55}));

    const std::vector<std::uint8_t> expected{
      0x00, 0x00, 0xC0, 0x00, 0x00, 0x01, 0xAA, 0x55
    };

    const auto serialized = serializedPacket(packet);
    return serialized == expected && packet.getPrimaryHeader().getDataLength() == 1U;
  });

  tester->unitTest("CRC16 covers primary header, secondary header and application data", []() {
    ccsds::Packet packet;
    TEST_VOID(packet.setSecondaryHeader({0x01, 0x02, 0x03}));
    TEST_VOID(packet.setApplicationData({0x04, 0x05}));

    const std::vector<std::uint8_t> expected{
      0x08, 0x00, 0xC0, 0x00, 0x00, 0x06,
      0x01, 0x02, 0x03, 0x04, 0x05,
      0x99, 0x03
    };

    return serializedPacket(packet) == expected;
  });

  tester->unitTest("Configured CRC16 parameters remain effective", []() {
    ccsds::Packet packet;
    packet.setCrcConfig(0x1021, 0x0000, 0x0000);
    TEST_VOID(packet.setApplicationData({0xAA, 0x55}));

    const std::vector<std::uint8_t> expected{
      0x00, 0x00, 0xC0, 0x00, 0x00, 0x03, 0xAA, 0x55, 0x1F, 0x85
    };

    return serializedPacket(packet) == expected;
  });

  tester->unitTest("Independent minimum packet vector encodes and decodes", []() {
    std::vector<std::uint8_t> expected;
    if (!readHexResource("ccsds_golden_minimum_crc16.hex", expected)) return false;

    ccsds::Packet generated;
    if (serializedPacket(generated) != expected) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize(expected));
    const auto &header = decoded.getPrimaryHeader();
    return expected.size() == 8U
           && header.getVersionNumber() == 0U
           && header.getType() == 0U
           && header.getSecondaryHeaderFlag() == 0U
           && header.getAPID() == 0U
           && header.getSequenceFlags() == ccsds::UNSEGMENTED
           && header.getSequenceCount() == 0U
           && header.getDataLength() == 1U
           && decoded.getApplicationDataBytes().empty()
           && decoded.getCRC() == 0xAD95U;
  });

  tester->unitTest("Independent ordinary CRC16 vector encodes and decodes", []() {
    std::vector<std::uint8_t> expected;
    if (!readHexResource("ccsds_golden_no_secondary_crc16.hex", expected)) return false;

    ccsds::Packet generated;
    TEST_VOID(generated.setApplicationData({0xAA, 0x55}));
    if (serializedPacket(generated) != expected) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getPrimaryHeader().getSecondaryHeaderFlag() == 0U
           && decoded.getPrimaryHeader().getDataLength() == 3U
           && decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0xAA, 0x55})
           && decoded.getCRC() == 0x2EBBU;
  });

  tester->unitTest("Independent custom secondary-header vector encodes and decodes", []() {
    std::vector<std::uint8_t> expected;
    if (!readHexResource("ccsds_golden_custom_secondary_crc16.hex", expected)) return false;

    ccsds::Packet generated;
    TEST_VOID(generated.setSecondaryHeader({0x01, 0x02, 0x03}));
    TEST_VOID(generated.setApplicationData({0x04, 0x05}));
    if (serializedPacket(generated) != expected) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize(expected, 3U));
    return decoded.getPrimaryHeader().getSecondaryHeaderFlag() == 1U
           && decoded.getPrimaryHeader().getDataLength() == 6U
           && decoded.getSecondaryHeaderBytes() == std::vector<std::uint8_t>({0x01, 0x02, 0x03})
           && decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0x04, 0x05})
           && decoded.getCRC() == 0x9903U;
  });

  tester->unitTest("Independent CRC-disabled vector encodes and decodes", []() {
    std::vector<std::uint8_t> expected;
    if (!readHexResource("ccsds_golden_no_crc.hex", expected)) return false;

    ccsds::Packet generated;
    generated.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(generated.setApplicationData({0xAA, 0x55}));
    if (serializedPacket(generated) != expected) return false;

    ccsds::Packet decoded;
    decoded.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(decoded.deserialize(expected));
    return decoded.getPrimaryHeader().getDataLength() == 1U
           && decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0xAA, 0x55})
           && decoded.getCRC() == 0U
           && decoded.getCRCVectorBytes().empty();
  });

  tester->unitTest("Independent APID and non-zero sequence vector encodes and decodes", []() {
    std::vector<std::uint8_t> expected;
    if (!readHexResource("ccsds_golden_apid_0123_seq_0123_crc16.hex", expected)) return false;

    ccsds::Packet generated;
    TEST_VOID(generated.setPrimaryHeader(ccsds::PrimaryHeader{
      0, 1, 0, 0x123, ccsds::UNSEGMENTED, 0x123, 0
    }));
    TEST_VOID(generated.setApplicationData({0xDE, 0xAD}));
    if (serializedPacket(generated) != expected) return false;

    ccsds::Packet decoded;
    TEST_VOID(decoded.deserialize(expected));
    const auto &header = decoded.getPrimaryHeader();
    return header.getVersionNumber() == 0U
           && header.getType() == 1U
           && header.getSecondaryHeaderFlag() == 0U
           && header.getAPID() == 0x123U
           && header.getSequenceFlags() == ccsds::UNSEGMENTED
           && header.getSequenceCount() == 0x123U
           && header.getDataLength() == 3U
           && decoded.getApplicationDataBytes() == std::vector<std::uint8_t>({0xDE, 0xAD})
           && decoded.getCRC() == 0xEBE4U;
  });

  tester->unitTest("Independent rollover concatenation decodes one packet at a time", []() {
    std::vector<std::uint8_t> expected;
    if (!readHexResource("ccsds_golden_rollover_concat_crc16.hex", expected)) return false;

    ccsds::Packet generatedFirst;
    TEST_VOID(generatedFirst.setPrimaryHeader(ccsds::PrimaryHeader{
      0, 0, 0, 1, ccsds::UNSEGMENTED, 0x3FFF, 0
    }));
    TEST_VOID(generatedFirst.setApplicationData({0xAA}));

    ccsds::Packet generatedSecond;
    TEST_VOID(generatedSecond.setPrimaryHeader(ccsds::PrimaryHeader{
      0, 0, 0, 1, ccsds::UNSEGMENTED, 0, 0
    }));
    TEST_VOID(generatedSecond.setApplicationData({0xBB}));

    auto generated = serializedPacket(generatedFirst);
    const auto generatedSecondBytes = serializedPacket(generatedSecond);
    generated.insert(generated.end(), generatedSecondBytes.begin(), generatedSecondBytes.end());
    if (generated != expected) return false;

    ccsds::Packet first;
    const auto firstConsumed = first.deserializeBounded(expected);
    if (!firstConsumed || firstConsumed.value() != 9U) return false;

    const std::vector<std::uint8_t> remaining(
      expected.begin() + static_cast<std::ptrdiff_t>(firstConsumed.value()), expected.end());
    ccsds::Packet second;
    const auto secondConsumed = second.deserializeBounded(remaining);
    if (!secondConsumed || secondConsumed.value() != 9U) return false;

    ccsds::Manager manager;
    manager.setAutoValidateEnable(false);
    TEST_VOID(manager.load(expected));
    const auto packets = manager.getPackets();

    return first.getPrimaryHeader().getAPID() == 1U
           && first.getPrimaryHeader().getSequenceCount() == 0x3FFFU
           && first.getApplicationDataBytes() == std::vector<std::uint8_t>({0xAA})
           && second.getPrimaryHeader().getAPID() == 1U
           && second.getPrimaryHeader().getSequenceCount() == 0U
           && second.getApplicationDataBytes() == std::vector<std::uint8_t>({0xBB})
           && packets.size() == 2U
           && packets[0].getPrimaryHeader().getSequenceCount() == 0x3FFFU
           && packets[1].getPrimaryHeader().getSequenceCount() == 0U;
  });

  tester->unitTest("Manager packet reads and reconstruction do not consume sequence state.", [] {
    ccsds::Packet protocolTemplate;
    protocolTemplate.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    protocolTemplate.setSequenceFlags(ccsds::FIRST_SEGMENT);
    protocolTemplate.setDataFieldSize(4U);

    ccsds::Packet first = protocolTemplate;
    first.setSequenceFlags(ccsds::FIRST_SEGMENT);
    TEST_VOID(first.setSequenceCount(0x3FFEU));
    TEST_VOID(first.setApplicationData({0xAAU, 0xBBU}));
    const auto firstBytes = first.serialize();
    if (!firstBytes) return false;

    ccsds::Packet last = protocolTemplate;
    last.setSequenceFlags(ccsds::LAST_SEGMENT);
    TEST_VOID(last.setSequenceCount(0x3FFFU));
    TEST_VOID(last.setApplicationData({0xCCU}));
    const auto lastBytes = last.serialize();
    if (!lastBytes) return false;

    ccsds::Manager manager;
    manager.setAutoUpdateEnable(false);
    TEST_VOID(manager.setPacketTemplate(protocolTemplate));
    TEST_VOID(manager.load(std::vector<ccsds::Packet>{first, last}));

    // The Manager sequence validator has already consumed both packets.
    // A random-access inspection must not consume the same sequence again.
    const auto lastRead1 = manager.getPacketBufferAtIndex(1U);
    const auto firstRead = manager.getPacketBufferAtIndex(0U);
    const auto lastRead2 = manager.getPacketBufferAtIndex(1U);
    if (!lastRead1 || !firstRead || !lastRead2
        || lastRead1.value() != lastBytes.value()
        || lastRead2.value() != lastBytes.value()
        || firstRead.value() != firstBytes.value()) return false;

    const auto payload1 = manager.getApplicationDataBuffer();
    const auto payload2 = manager.getApplicationDataBuffer();
    return payload1 && payload2
           && payload1.value() == std::vector<std::uint8_t>({0xAAU, 0xBBU, 0xCCU})
           && payload2.value() == payload1.value();
  });

  tester->unitTest("Manager full-width packet count and indices do not wrap at 65536.", [] {
    ccsds::Manager manager;
    if (manager.getTotalPackets() != 0U || manager.getTotalPacketsSize() != 0U)
      return false;

    ccsds::Packet packet;
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    packet.setDataFieldSize(1U);
    TEST_VOID(packet.setApplicationData(std::vector<std::uint8_t>{0xA5U}));
    const auto expected = packet.serialize();
    if (!expected) return false;

    // The Manager exposes caller-owned storage by reference. Populate the
    // boundary directly without running an artificial 65k-packet ingestion.
    manager.getPacketsReference().resize(65535U);
    if (manager.getTotalPacketsSize() != 65535U
        || manager.getTotalPackets() != 65535U) return false;
    manager.getPacketsReference().resize(65537U);
    manager.getPacketsReference().back() = packet;
    manager.setAutoValidateEnable(false);

    if (manager.getTotalPacketsSize() != 65537U
        || manager.getTotalPackets() != UINT16_MAX) return false;
    const auto payload = manager.getApplicationDataBufferAt(65536U);
    const auto buffer = manager.getPacketBufferAt(65536U);
    const auto invalid = manager.getApplicationDataBufferAt(65537U);
    if (!payload || !buffer || invalid
        || invalid.error().code() != ccsds::INVALID_DATA
        || payload.value() != std::vector<std::uint8_t>{0xA5U}
        || buffer.value() != expected.value()) return false;
    manager.clearPackets();
    return manager.getTotalPacketsSize() == 0U
        && manager.getTotalPackets() == 0U;
  });

  tester->unitTest("Packet hosted configuration is transactional on late failure.", [] {
    const std::string path{"ccsdspack_atomic_packet_config.cfg"};
    const auto writeConfig = [&](const char *payload) {
      std::ofstream out(path, std::ios::trunc);
      out << "ccsds_version_number:int=0\n"
          << "ccsds_APID:int=77\n"
          << "ccsds_segmented:bool=false\n"
          << "ccsds_type:bool=false\n"
          << "ccsds_packet_error_control:string=none\n"
          << "data_field_size:int=16\n"
          << "define_secondary_header:bool=false\n"
          << "application_data:bytes=" << payload << '\n';
      return static_cast<bool>(out);
    };

    ccsds::Packet packet;
    packet.setDataFieldSize(32U);
    TEST_VOID(packet.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(
        17U, 1U, 0x1234U, 0x0FU)));
    TEST_VOID(packet.setApplicationData(std::vector<std::uint8_t>{0x42U}));
    const auto before = packet.serialize();
    if (!before) return false;
    const auto originalHeader = packet.getSecondaryHeader();
    const auto originalCRC = packet.getCRC();
    const auto originalMode = packet.getPacketErrorControlMode();
    const auto originalSize = packet.getDataFieldMaximumSize();

    // Mutates type, APID, CRC mode, sequence and secondary-header selection
    // inside the staged packet, then fails on oversized application data.
    const char *oversized =
      "[0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,"
      "0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x10,0x11]";
    if (!writeConfig(oversized)) return false;
    const auto rejected = packet.loadFromConfigFile(path);
    std::remove(path.c_str());
    const auto after = packet.serialize();
    if (rejected || !after
        || originalHeader != packet.getSecondaryHeader()
        || packet.getDataFieldMaximumSize() != originalSize
        || packet.getPacketErrorControlMode() != originalMode
        || packet.getCRC() != originalCRC
        || after.value() != before.value()) {
      std::fprintf(stderr,
        "config-atomic rejection: unexpected-success=%d after-valid=%d "
        "header-same=%d size-same=%d mode-same=%d crc-same=%d bytes-same=%d\n",
        static_cast<int>(static_cast<bool>(rejected)),
        static_cast<int>(static_cast<bool>(after)),
        static_cast<int>(originalHeader == packet.getSecondaryHeader()),
        static_cast<int>(packet.getDataFieldMaximumSize() == originalSize),
        static_cast<int>(packet.getPacketErrorControlMode() == originalMode),
        static_cast<int>(packet.getCRC() == originalCRC),
        static_cast<int>(after && after.value() == before.value()));
      return false;
    }

    // A valid configuration must commit all changes as one transaction.
    if (!writeConfig("[0xA5]")) return false;
    const auto accepted = packet.loadFromConfigFile(path);
    std::remove(path.c_str());
    const auto validWire = packet.serialize();
    const bool pass = accepted && validWire
        && packet.getPrimaryHeader().getAPID() == 77U
        && packet.getPacketErrorControlMode()
             == ccsds::PacketErrorControlMode::None
        && packet.getDataField().getDataFieldAbsoluteBytesSize() == 16U
        && !packet.getSecondaryHeader()
        && packet.getApplicationDataBytes()
             == std::vector<std::uint8_t>{0xA5U};
    if (!pass) {
      std::fprintf(stderr,
        "config-atomic commit: accepted=%d serialized=%d apid=%u mode=%d "
        "capacity=%u secondary=%d app-size=%zu\n",
        static_cast<int>(static_cast<bool>(accepted)),
        static_cast<int>(static_cast<bool>(validWire)),
        static_cast<unsigned>(packet.getPrimaryHeader().getAPID()),
        static_cast<int>(packet.getPacketErrorControlMode()
              == ccsds::PacketErrorControlMode::None),
        static_cast<unsigned>(packet.getDataField().getDataFieldAbsoluteBytesSize()),
        static_cast<int>(static_cast<bool>(packet.getSecondaryHeader())),
        packet.getApplicationDataBytes().size());
    }
    return pass;
  });

  tester->unitTest("Maximum Packet Data Length value is encoded", []() {
    ccsds::Packet packet;
    packet.setDataFieldSize(0xFFFEU);
    TEST_VOID(packet.setApplicationData(std::vector<std::uint8_t>(0xFFFEU, 0x00)));

    const auto serialized = serializedPacket(packet);
    return serialized.size() == 0x10006U
           && serialized[4] == 0xFF
           && serialized[5] == 0xFF
           && packet.getPrimaryHeader().getDataLength() == 0xFFFFU;
  });

  tester->unitTest("DataField raw secondary-header APIs reject null and wrapped lengths", [] {
    ccsds::DataField field;
    field.setDataPacketSize(3U);
    TEST_VOID(field.setApplicationData(std::vector<std::uint8_t>{0x11U, 0x22U}));
    const std::uint8_t byte = 0x33U;
    const auto huge = std::numeric_limits<std::size_t>::max();

    const auto nullTyped = field.setSecondaryHeader(nullptr, 1U, "PUS:revC:TC");
    const auto nullOpaque = field.setSecondaryHeader(nullptr, 1U);
    if (nullTyped || nullOpaque
        || nullTyped.error().code() != ccsds::NULL_POINTER
        || nullOpaque.error().code() != ccsds::NULL_POINTER) return false;

    const auto oversizedTyped = field.setSecondaryHeader(&byte, huge, "PUS:revC:TC");
    const auto oversizedOpaque = field.setSecondaryHeader(&byte, huge);
    const auto oversizedApplication = field.setApplicationData(&byte, huge);
    if (oversizedTyped || oversizedOpaque || oversizedApplication
        || oversizedTyped.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
        || oversizedOpaque.error().code() != ccsds::INVALID_SECONDARY_HEADER_DATA
        || oversizedApplication.error().code() != ccsds::INVALID_APPLICATION_DATA)
      return false;

    // Exact remaining capacity succeeds, and a one-byte overflow does not
    // change the previously installed opaque header.
    TEST_VOID(field.setSecondaryHeader(&byte, 1U));
    const std::uint8_t twoBytes[] = {0x44U, 0x55U};
    const auto tooLarge = field.setSecondaryHeader(twoBytes, 2U);
    return !tooLarge
           && tooLarge.error().code() == ccsds::INVALID_SECONDARY_HEADER_DATA
           && field.getSecondaryHeaderBytes() == std::vector<std::uint8_t>({0x33U})
           && field.getApplicationData() == std::vector<std::uint8_t>({0x11U, 0x22U});
  });

  tester->unitTest("C++ capacity subset respects CCSDS maximum and optional CRC trailer.", [] {
    ccsds::Packet packet;
    packet.setDataFieldSize(UINT16_MAX);
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
    TEST_VOID(packet.setApplicationData(
      std::vector<std::uint8_t>(static_cast<std::size_t>(UINT16_MAX), 0x5AU)));
    const auto noCrc = packet.serialize();
    if (!noCrc || noCrc.value().size() != 6U + static_cast<std::size_t>(UINT16_MAX)
        || packet.getPrimaryHeader().getDataLength() != UINT16_MAX - 1U)
      return false;

    // Packet Data Length counts optional CRC bytes as part of the 65,536
    // octets that the six-byte primary header can represent.
    packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
    const auto tooLong = packet.serialize();
    if (tooLong || tooLong.error().code() != ccsds::INVALID_DATA) return false;

    TEST_VOID(packet.setApplicationData(
      std::vector<std::uint8_t>(static_cast<std::size_t>(UINT16_MAX - 1U), 0x5AU)));
    const auto maximumWire = packet.serialize();
    if (!maximumWire || maximumWire.value().size() != 65542U
        || packet.getPrimaryHeader().getDataLength() != UINT16_MAX)
      return false;

    // The existing 16-bit C++ content budget is deliberately narrower
    // than C11's complete legal 65,536-octet no-CRC data-field range.
    const auto overflow = packet.setApplicationData(
      std::vector<std::uint8_t>(65536U, 0x5AU));
    const auto after = packet.serialize();
    return !overflow && overflow.error().code() == ccsds::INVALID_APPLICATION_DATA
        && after && after.value() == maximumWire.value();
  });

  tester->unitTest("Packet Data Length overflow is rejected", []() {
    ccsds::Packet packet;
    packet.setDataFieldSize(0xFFFFU);
    TEST_VOID(packet.setApplicationData(std::vector<std::uint8_t>(0xFFFFU, 0x00)));
    const auto result = packet.serialize();
    return !result && result.error().code() == ccsds::INVALID_DATA;
  });
}
