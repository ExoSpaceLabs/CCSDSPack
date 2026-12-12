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
  ccsds::pus::rev_c::TmTailoring tailoring;
  tailoring.timestampPresent = true;
  tailoring.cuc = {ccsds::time::Epoch::Ccsds1958Tai,
                   ccsds::time::PFieldMode::Implicit, 4U, 0U};

  ccsds::Packet packet;
  // Example mission selects CRC-16/CCITT-FALSE and implicit four-octet CUC.
  packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
  if (const auto result = packet.setPrimaryHeader(ccsds::PrimaryHeader{
        0U, 1U, 0U, 0x456U, ccsds::UNSEGMENTED, 8U, 0U}); !result) {
    return fail("setPrimaryHeader", result.error());
  }
  if (const auto result = packet.setSecondaryHeader(
        std::make_shared<ccsds::pus::rev_c::TmHeader>(
          tailoring, 3U, 25U, 7U, 0x0102U, 5U,
          ccsds::time::CucTime{0x11223344U, 0U})); !result) {
    return fail("setSecondaryHeader", result.error());
  }
  if (const auto result = packet.setApplicationData({0x80U, 0x81U}); !result) {
    return fail("setApplicationData", result.error());
  }

  const auto wireResult = packet.serialize();
  if (!wireResult) return fail("serialize", wireResult.error());
  const auto &wire = wireResult.value();

  // Literal wire vector, including the numeric time tag and CRC trailer.
  const std::vector<std::uint8_t> expected{
    0x0CU, 0x56U, 0xC0U, 0x08U, 0x00U, 0x0EU,
    0x25U, 0x03U, 0x19U, 0x00U, 0x07U, 0x01U, 0x02U,
    0x11U, 0x22U, 0x33U, 0x44U, 0x80U, 0x81U, 0x35U, 0x63U
  };
  if (wire != expected) return 1;

  // Typed parsing accepts the same optional tailoring when the wire layout needs it.
  ccsds::Packet decoded;
  decoded.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
  const auto consumed = decoded.deserializeBounded<ccsds::pus::rev_c::TmHeader>(
    wire, tailoring);
  if (!consumed) return fail("deserializeBounded", consumed.error());

  const auto header = std::static_pointer_cast<const ccsds::pus::rev_c::TmHeader>(
    decoded.getSecondaryHeader());
  if (consumed.value() != wire.size() || !header
      || header->getServiceType() != 3U || header->getServiceSubtype() != 25U
      || header->getMessageTypeCounter() != 7U || header->getDestinationId() != 0x0102U
      || header->getTimeReferenceStatus() != 5U
      || header->getTimestamp() != ccsds::time::CucTime{0x11223344U, 0U}
      || decoded.getDirection() != ccsds::PacketDirection::Telemetry
      || decoded.getApplicationDataBytes() != std::vector<std::uint8_t>({0x80U, 0x81U})) {
    std::cerr << "PUS-C telemetry did not round-trip\n";
    return 1;
  }

  std::cout << header->getType() << ": " << wire.size() << " bytes\n";
  return 0;
}
