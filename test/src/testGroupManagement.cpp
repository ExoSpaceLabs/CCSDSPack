// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include <cstdio>
#include <iostream>
#include <memory>
#include <vector>
#include "CCSDSManager.h"
#include "CCSDSResult.h"
#include "CCSDSUtils.h"
#include "tests.h"

namespace {
  ccsds::Packet makePacket(
      const std::uint16_t apid = 1U,
      const ccsds::ESequenceFlag flags = ccsds::UNSEGMENTED,
      const std::uint16_t count = 0U,
      const ccsds::PacketErrorControlMode mode = ccsds::PacketErrorControlMode::CRC16,
      const std::uint8_t version = 0U,
      const std::uint8_t type = 0U,
      const std::uint8_t secondaryHeaderFlag = 0U) {
    ccsds::Packet packet;
    packet.setPacketErrorControlMode(mode);
    const auto result = packet.setPrimaryHeader(
      ccsds::PrimaryHeader{version, type, secondaryHeaderFlag, apid, flags, count, 0});
    if (!result) {
      std::cerr << "[ Error ]: " << result.error().message() << '\n';
    }
    return packet;
  }

  ccsds::Packet finalizedPacket(const std::uint16_t apid,
                                const ccsds::ESequenceFlag flags,
                                const std::uint16_t count,
                                const std::uint8_t type = 0U) {
    auto packet = makePacket(apid, flags, count, ccsds::PacketErrorControlMode::CRC16,
                             0U, type, 0U);
    const auto result = packet.setApplicationData({1, 2});
    if (!result || !packet.serialize()) {
      return {};
    }
    packet.setUpdatePacketEnable(false);
    return packet;
  }

  bool hasValidDefaultCRC(const std::vector<std::uint8_t> &packet) {
    if (packet.size() < 8U) return false;
    const auto expected = ccsds::crc16(std::vector<std::uint8_t>(packet.begin(), packet.end() - 2));
    const auto received = static_cast<std::uint16_t>(
      (static_cast<std::uint16_t>(packet[packet.size() - 2]) << 8U) | packet.back());
    return expected == received;
  }
}

void testGroupManagement(TestManager *tester, const std::string &description) {
  std::cout << "  testGroupManagement: " << description << std::endl;

  tester->unitTest("Manager advances sequence count for unsegmented packets.", [] {
    ccsds::Manager manager(makePacket(1, ccsds::UNSEGMENTED, 5));
    manager.setAutoValidateEnable(false);
    manager.setDataFieldSize(5);

    TEST_VOID(manager.setApplicationData({1, 2, 3}));
    auto packets = manager.getPackets();
    if (packets.size() != 1U
        || packets[0].getPrimaryHeader().getSequenceFlags() != ccsds::UNSEGMENTED
        || packets[0].getPrimaryHeader().getSequenceCount() != 5U
        || manager.getSequenceCount() != 6U) {
      return false;
    }

    TEST_VOID(manager.setApplicationData({4, 5}));
    packets = manager.getPackets();
    return packets.size() == 1U
           && packets[0].getPrimaryHeader().getSequenceCount() == 6U
           && manager.getSequenceCount() == 7U;
  });

  tester->unitTest("Unsegmented packets support explicit non-zero sequence counts.", [] {
    ccsds::Packet packet;
    packet.setSequenceFlags(ccsds::UNSEGMENTED);
    TEST_VOID(packet.setSequenceCount(123));
    TEST_VOID(packet.setApplicationData({0xAA}));
    const auto encoded = serializedPacket(packet);
    return !encoded.empty()
           && packet.getPrimaryHeader().getSequenceCount() == 123U
           && (static_cast<std::uint16_t>(encoded[2] & 0x3FU) << 8U | encoded[3]) == 123U;
  });

  tester->unitTest("Manager segments data with consecutive sequence counts.", [] {
    ccsds::Manager manager(makePacket(1, ccsds::FIRST_SEGMENT, 10));
    manager.setAutoValidateEnable(false);
    manager.setDataFieldSize(5);
    TEST_VOID(manager.setApplicationData({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));

    const auto packets = manager.getPackets();
    if (packets.size() != 3U) return false;
    const auto &h0 = packets[0].getPrimaryHeader();
    const auto &h1 = packets[1].getPrimaryHeader();
    const auto &h2 = packets[2].getPrimaryHeader();
    return h0.getSequenceFlags() == ccsds::FIRST_SEGMENT
           && h1.getSequenceFlags() == ccsds::CONTINUING_SEGMENT
           && h2.getSequenceFlags() == ccsds::LAST_SEGMENT
           && h0.getSequenceCount() == 10U
           && h1.getSequenceCount() == 11U
           && h2.getSequenceCount() == 12U
           && manager.getSequenceCount() == 13U;
  });

  tester->unitTest("Manager owns C11-planned segment spans and preserves literal wire bytes.", [] {
    ccsds::Manager manager(makePacket(42U, ccsds::FIRST_SEGMENT, 0x3FFFU,
                                      ccsds::PacketErrorControlMode::None));
    manager.setAutoValidateEnable(false);
    manager.setDataFieldSize(2U);
    {
      std::vector<std::uint8_t> source{0x11U, 0x22U, 0x33U, 0x44U, 0x55U};
      TEST_VOID(manager.setApplicationData(source));
      source.assign(source.size(), 0U);
    }
    const std::vector<std::vector<std::uint8_t>> expected{
      {0U, 0x2AU, 0x7FU, 0xFFU, 0U, 1U, 0x11U, 0x22U},
      {0U, 0x2AU, 0U, 0U, 0U, 1U, 0x33U, 0x44U},
      {0U, 0x2AU, 0x80U, 1U, 0U, 0U, 0x55U}};
    auto packets = manager.getPackets();
    if (packets.size() != expected.size() || manager.getSequenceCount() != 2U)
      return false;
    for (std::size_t i = 0U; i < packets.size(); ++i) {
      const auto encoded = packets[i].serialize();
      if (!encoded || encoded.value() != expected[i]) return false;
    }

    // A subsequent rejected operation must not replace the committed collection
    // or advance the sequence counter.
    manager.setDataFieldSize(0U);
    const auto rejected = manager.setApplicationData({0x99U});
    if (rejected || manager.getSequenceCount() != 2U) return false;
    packets = manager.getPackets();
    if (packets.size() != expected.size()) return false;
    for (std::size_t i = 0U; i < packets.size(); ++i) {
      const auto encoded = packets[i].serialize();
      if (!encoded || encoded.value() != expected[i]) return false;
    }
    return true;
  });

  tester->unitTest("Manager sequence count rolls over modulo 16384.", [] {
    ccsds::Manager manager(makePacket(1, ccsds::FIRST_SEGMENT, 0x3FFFU));
    manager.setAutoValidateEnable(false);
    manager.setDataFieldSize(2);
    TEST_VOID(manager.setApplicationData({1, 2, 3}));

    const auto packets = manager.getPackets();
    return packets.size() == 2U
           && packets[0].getPrimaryHeader().getSequenceCount() == 0x3FFFU
           && packets[1].getPrimaryHeader().getSequenceCount() == 0U
           && manager.getSequenceCount() == 1U;
  });

  tester->unitTest("Manager manual sequence mode preserves the configured count.", [] {
    ccsds::Manager manager(makePacket());
    manager.setAutoValidateEnable(false);
    manager.setAutoSequenceCountEnable(false);
    TEST_VOID(manager.setSequenceCount(42));
    manager.setDataFieldSize(2);
    TEST_VOID(manager.setApplicationData({1, 2, 3, 4, 5}));

    const auto packets = manager.getPackets();
    if (packets.size() != 3U || manager.getSequenceCount() != 42U
        || manager.getAutoSequenceCountEnable()) {
      return false;
    }
    for (const auto &packet : packets) {
      if (packet.getPrimaryHeader().getSequenceCount() != 42U) return false;
    }
    return true;
  });

  tester->unitTest("Clearing packets resets the stream counter.", [] {
    ccsds::Manager manager(makePacket(1, ccsds::UNSEGMENTED, 8));
    manager.setAutoValidateEnable(false);
    TEST_VOID(manager.setApplicationData({1}));
    if (manager.getSequenceCount() != 9U) return false;
    manager.clearPackets();
    return manager.getSequenceCount() == 0U && manager.getPackets().empty();
  });

  tester->unitTest("Template-bound Manager enforces the complete packet identifier.", [] {
    ccsds::Manager manager(makePacket(0x123, ccsds::UNSEGMENTED, 0,
                                      ccsds::PacketErrorControlMode::CRC16,
                                      0, 1, 1));
    manager.setAutoValidateEnable(false);

    if (!manager.addPacket(makePacket(0x123, ccsds::FIRST_SEGMENT, 7,
                                      ccsds::PacketErrorControlMode::CRC16,
                                      0, 1, 1))) {
      return false;
    }
    if (manager.addPacket(makePacket(0x124, ccsds::UNSEGMENTED, 0,
                                     ccsds::PacketErrorControlMode::CRC16,
                                     0, 1, 1))) {
      return false;
    }
    if (manager.addPacket(makePacket(0x123, ccsds::UNSEGMENTED, 0,
                                     ccsds::PacketErrorControlMode::CRC16,
                                     0, 0, 1))) {
      return false;
    }
    if (manager.addPacket(makePacket(0x123, ccsds::UNSEGMENTED, 0,
                                     ccsds::PacketErrorControlMode::CRC16,
                                     0, 1, 0))) {
      return false;
    }
    return !manager.addPacket(makePacket(0x123, ccsds::UNSEGMENTED, 0,
                                         ccsds::PacketErrorControlMode::CRC16,
                                         1, 1, 1));
  });

  tester->unitTest("Manager without a template binds to the first packet identifier.", [] {
    ccsds::Manager manager;
    manager.setAutoValidateEnable(false);
    TEST_VOID(manager.addPacket(makePacket(1, ccsds::FIRST_SEGMENT, 1,
                                           ccsds::PacketErrorControlMode::CRC16,
                                           0, 0, 0)));
    TEST_VOID(manager.addPacket(makePacket(1, ccsds::LAST_SEGMENT, 2,
                                           ccsds::PacketErrorControlMode::CRC16,
                                           0, 0, 0)));
    if (manager.addPacket(makePacket(2, ccsds::UNSEGMENTED, 3))) return false;

    manager.clear();
    TEST_VOID(manager.addPacket(makePacket(2, ccsds::UNSEGMENTED, 0)));
    return manager.getTotalPackets() == 1U
           && manager.getPackets()[0].getPrimaryHeader().getAPID() == 2U;
  });

  tester->unitTest("Packet collection loads reject mixed identifiers transactionally.", [] {
    ccsds::Manager manager;
    manager.setAutoValidateEnable(false);
    const std::vector<ccsds::Packet> packets{
      makePacket(1, ccsds::FIRST_SEGMENT, 1),
      makePacket(2, ccsds::LAST_SEGMENT, 2)
    };
    return !manager.load(packets)
           && manager.getTotalPackets() == 0U
           && manager.getSequenceCount() == 0U;
  });

  tester->unitTest("Concatenated buffer loads reject mixed identifiers transactionally.", [] {
    auto packet1 = finalizedPacket(1, ccsds::FIRST_SEGMENT, 1, 0);
    auto packet2 = finalizedPacket(1, ccsds::LAST_SEGMENT, 2, 1);
    auto buffer = serializedPacket(packet1);
    const auto bytes2 = serializedPacket(packet2);
    buffer.insert(buffer.end(), bytes2.begin(), bytes2.end());

    ccsds::Manager manager;
    manager.setAutoValidateEnable(false);
    return !manager.load(buffer)
           && manager.getTotalPackets() == 0U
           && manager.getSequenceCount() == 0U;
  });

  tester->unitTest("Manager creates one compliant unsegmented packet.", [] {
    ccsds::Manager manager(makePacket());
    manager.setAutoValidateEnable(false);
    manager.setDataFieldSize(5);
    TEST_VOID(manager.setApplicationData({1, 2, 3, 4, 5}));

    std::vector<std::uint8_t> packet;
    TEST_RET(packet, manager.getPacketBufferAtIndex(0));
    return manager.getTotalPackets() == 1U
           && packet.size() == 13U
           && packet[4] == 0x00
           && packet[5] == 0x06
           && hasValidDefaultCRC(packet);
  });

  tester->unitTest("Manager loads concatenated compliant packets and rejects truncation.", [] {
    ccsds::Manager producer(makePacket(1, ccsds::FIRST_SEGMENT, 1));
    producer.setAutoValidateEnable(false);
    producer.setDataFieldSize(5);
    const std::vector<std::uint8_t> input{1, 2, 3, 4, 5, 1, 2, 3, 4, 5, 6, 7};
    TEST_VOID(producer.setApplicationData(input));
    const auto buffer = serializedPackets(producer);

    ccsds::Manager consumer;
    consumer.setAutoValidateEnable(false);
    TEST_VOID(consumer.load(buffer));
    std::vector<std::uint8_t> reassembled;
    TEST_RET(reassembled, consumer.getApplicationDataBuffer());
    if (consumer.getTotalPackets() != 3U || reassembled != input
        || serializedPackets(consumer) != buffer) {
      return false;
    }

    auto truncated = buffer;
    truncated.pop_back();
    ccsds::Manager invalidConsumer;
    invalidConsumer.setAutoValidateEnable(false);
    return !invalidConsumer.load(truncated);
  });

  tester->unitTest("Manager inserts and consumes sync patterns.", [] {
    ccsds::Manager producer(makePacket(1, ccsds::FIRST_SEGMENT, 1));
    producer.setAutoValidateEnable(false);
    producer.setDataFieldSize(3);
    producer.setSyncPatternEnable(true);
    TEST_VOID(producer.setApplicationData({1, 2, 3, 4, 5}));
    const auto framed = serializedPackets(producer);
    if (framed.size() < 4U || framed[0] != 0x1A || framed[1] != 0xCF
        || framed[2] != 0xFC || framed[3] != 0x1D) {
      return false;
    }

    ccsds::Manager consumer;
    consumer.setAutoValidateEnable(false);
    consumer.setSyncPatternEnable(true);
    TEST_VOID(consumer.load(framed));
    std::vector<std::uint8_t> data;
    TEST_RET(data, consumer.getApplicationDataBuffer());
    return data == std::vector<std::uint8_t>({1, 2, 3, 4, 5});
  });

  tester->unitTest("Manager writes and reads compliant packet buffers.", [] {
    ccsds::Manager producer(makePacket(1, ccsds::FIRST_SEGMENT, 1));
    producer.setAutoValidateEnable(false);
    producer.setDataFieldSize(4);
    TEST_VOID(producer.setApplicationData({1, 2, 3, 4, 5, 6}));
    const auto expected = serializedPackets(producer);
    const std::string path = "test_resources/myPackets.bin";
    TEST_VOID(producer.write(path));

    ccsds::Manager consumer;
    consumer.setAutoValidateEnable(false);
    TEST_VOID(consumer.read(path));
    std::remove(path.c_str());
    return serializedPackets(consumer) == expected;
  });

  tester->unitTest("Manager preserves secondary headers while segmenting.", [] {
    ccsds::Packet packet = makePacket(1, ccsds::FIRST_SEGMENT, 1);
    TEST_VOID(packet.setSecondaryHeader({0x02, 0x04, 0x05, 0x06, 0x07, 0x0A, 0x00, 0x00}));

    ccsds::Manager manager(packet);
    manager.setAutoValidateEnable(false);
    manager.setDataFieldSize(13);
    TEST_VOID(manager.setApplicationData({1, 2, 3, 4, 5, 1, 2, 3, 4, 5, 6, 7}));
    const auto packets = manager.getPackets();
    return packets.size() == 3U
           && packets[0].getApplicationDataBytes().size() == 5U
           && packets[1].getApplicationDataBytes().size() == 5U
           && packets[2].getApplicationDataBytes().size() == 2U
           && packets[0].getSecondaryHeaderFlag()
           && packets[1].getSecondaryHeaderFlag()
           && packets[2].getSecondaryHeaderFlag();
  });

  tester->unitTest("Manager supports CRC-disabled templates.", [] {
    ccsds::Manager manager(makePacket(1, ccsds::UNSEGMENTED, 0,
                                      ccsds::PacketErrorControlMode::None));
    manager.setAutoValidateEnable(false);
    TEST_VOID(manager.setApplicationData({0xAA, 0x55}));

    std::vector<std::uint8_t> serialized;
    TEST_RET(serialized, manager.getPacketBufferAtIndex(0));
    return serialized == std::vector<std::uint8_t>({0x00, 0x01, 0xC0, 0x00,
                                                     0x00, 0x01, 0xAA, 0x55});
  });

  tester->unitTest("Manager propagates packet serialization errors.", [] {
    ccsds::Manager manager;
    manager.setAutoValidateEnable(false);
    TEST_VOID(manager.addPacket(makePacket(1U, ccsds::UNSEGMENTED, 0U,
                                           ccsds::PacketErrorControlMode::CRC16,
                                           1U)));

    const auto result = manager.getPacketsBuffer();
    return !result && result.error().code() == ccsds::INVALID_HEADER_DATA;
  });

  tester->unitTest("Manager rejects data without a template or with an empty payload.", [] {
    ccsds::Manager manager;
    if (manager.setApplicationData({1})) return false;
    TEST_VOID(manager.setPacketTemplate(makePacket()));
    return !manager.setApplicationData({});
  });

  std::cout << std::endl;
}
