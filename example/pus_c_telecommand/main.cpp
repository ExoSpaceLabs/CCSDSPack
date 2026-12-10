// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

#include <CCSDSPack.h>
#include <iostream>
#include <memory>
#include <vector>

namespace {
  int fail(const char *operation, const ccsds::Error &error) {
    std::cerr << operation << ": " << error.message() << '\n';
    return error.code() == ccsds::NONE ? 1 : error.code();
  }
}

int main() {
  ccsds::Packet packet;
  // Example mission selects CRC-16/CCITT-FALSE as its packet checksum.
  packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
  if (const auto result = packet.setPrimaryHeader(ccsds::PrimaryHeader{
        0U, 0U, 0U, 0x123U, ccsds::UNSEGMENTED, 7U, 0U}); !result) {
    return fail("setPrimaryHeader", result.error());
  }

  // Revision C + Telecommand are intrinsic to this concrete header type.
  // Installing it also synchronizes the CCSDS primary-header Packet Type.
  if (const auto result = packet.setSecondaryHeader(
        std::make_shared<ccsds::pus::rev_c::TcHeader>(
          17U, 1U, 0x1234U, 0x09U)); !result) {
    return fail("setSecondaryHeader", result.error());
  }
  if (const auto result = packet.setApplicationData({0x60U, 0x70U}); !result) {
    return fail("setApplicationData", result.error());
  }

  const auto wireResult = packet.serialize();
  if (!wireResult) return fail("serialize", wireResult.error());
  const auto &wire = wireResult.value();

  // Literal Space Packet and PUS-C header vector; application bytes are illustrative.
  const std::vector<std::uint8_t> expected{
    0x19U, 0x23U, 0xC0U, 0x07U, 0x00U, 0x08U,
    0x29U, 0x11U, 0x01U, 0x12U, 0x34U, 0x60U, 0x70U, 0xFEU, 0xB9U
  };
  if (wire != expected) return 1;

  // Match the transmitting endpoint's PEC and concrete header layout.
  ccsds::Packet decoded;
  decoded.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
  const auto consumed = decoded.deserializeBounded<ccsds::pus::rev_c::TcHeader>(wire);
  if (!consumed) return fail("deserializeBounded", consumed.error());

  const auto header = std::static_pointer_cast<const ccsds::pus::rev_c::TcHeader>(
    decoded.getSecondaryHeader());
  if (consumed.value() != wire.size() || !header
      || header->getServiceType() != 17U || header->getServiceSubtype() != 1U
      || header->getSourceId() != 0x1234U || header->getAcknowledgementFlags() != 0x09U
      || decoded.getDirection() != ccsds::PacketDirection::Telecommand
      || decoded.getApplicationDataBytes() != std::vector<std::uint8_t>({0x60U, 0x70U})) {
    std::cerr << "PUS-C telecommand did not round-trip\n";
    return 1;
  }

  std::cout << header->getType() << ": " << wire.size() << " bytes\n";
  return 0;
}
