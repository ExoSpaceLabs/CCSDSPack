// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

/** @file exec_decoder.cpp @brief Command-line decoder for CCSDS Space Packet streams. */

#include <chrono>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "CCSDSPack.h"
#include "exec_utils.h"

namespace {
void printHelpDecoder() {
  std::cout
    << "Usage: ccsds_decoder [OPTIONS]\n"
    << "Decode adjacent CCSDS Space Packets and reassemble application data.\n\n"
    << "Mandatory parameters:\n"
    << "  -i, --input <filename>                 Input packet-stream file\n"
    << "  -o, --output <filename>                Reassembled application-data file\n"
    << "  -c, --config <filename>                Packet template configuration\n\n"
    << "Optional parameters:\n"
    << "  -e, --packet-error-control <mode>      crc16 or none; overrides config\n"
    << "                                           (default: config, otherwise crc16)\n"
    << "  -t, --trailing-output <filename>       Save bytes after the last complete packet\n"
    << "  -v, --verbose                         Print decoded packet information\n"
    << "  -h, --help                            Show this help message\n\n"
    << "Packet boundaries are taken from each encoded Packet Data Length field.\n"
    << "A suffix that cannot form another complete packet is left unconsumed and\n"
    << "can be saved with --trailing-output. Use ccsds_validator for strict stream checks.\n";
}

struct DecoderConfig {
  bool validationEnable{};
  bool syncPatternEnable{};
  std::uint32_t syncPattern{0x1ACFFC1DU};
};

ccsds::Result<DecoderConfig> readDecoderConfig(const ccsds::Config &cfg) {
  DecoderConfig settings;
  RET_IF_ERR_MSG(!cfg.isKey("validation_enable"),
                 static_cast<ccsds::ErrorCode>(CONFIG_MISSING_PARAMETER),
                 "Config: Missing bool field: validation_enable");
  ASSIGN_CP(settings.validationEnable, cfg.get<bool>("validation_enable"));

  FORWARD_RESULT(readCliFraming(cfg, settings.syncPatternEnable, settings.syncPattern));
  return settings;
}
}

int main(const int argc, char *argv[]) {
  const std::string appName = "ccsds_decoder";
  std::unordered_map<std::string, std::string> allowed{
    {"h", "help"}, {"v", "verbose"}, {"i", "input"},
    {"o", "output"}, {"c", "config"}, {"e", "packet-error-control"},
    {"t", "trailing-output"}
  };
  const std::set<std::string> booleanArgs{"verbose", "help"};
  std::unordered_map<std::string, std::string> args{
    {"verbose", "false"}, {"help", "false"}
  };

  const auto start = std::chrono::high_resolution_clock::now();
  if (const auto result = parseArguments(argc, argv, allowed, args, booleanArgs); !result) {
    return printCliError(result.error());
  }
  if (args["help"] == "true") {
    printHelpDecoder();
    return 0;
  }

  std::string input;
  std::string output;
  std::string configFile;
  {
    auto result = requireCliPath(args, "input", "Input file");
    if (!result) { printHelpDecoder(); return printCliError(result.error()); }
    input = result.value();
  }
  {
    auto result = requireCliPath(args, "output", "Output file");
    if (!result) { printHelpDecoder(); return printCliError(result.error()); }
    output = result.value();
  }
  {
    auto result = requireCliPath(args, "config", "Configuration file");
    if (!result) { printHelpDecoder(); return printCliError(result.error()); }
    configFile = result.value();
  }

  if (const auto result = checkCliFile(input, "Input file"); !result)
    return printCliError(result.error());
  if (const auto result = checkCliFile(configFile, "Configuration file"); !result)
    return printCliError(result.error());

  customConsole(appName, "reading CCSDS configuration file: " + configFile);
  ccsds::Config cfg;
  if (const auto result = cfg.load(configFile); !result) return printCliError(result.error());

  DecoderConfig settings;
  {
    const auto result = readDecoderConfig(cfg);
    if (!result) return printCliError(result.error());
    settings = result.value();
  }

  ccsds::Packet templatePacket;
  if (const auto result = configureCliTemplate(templatePacket, cfg, args); !result) {
    return printCliError(result.error());
  }

  ccsds::Manager manager;
  if (const auto result = manager.setPacketTemplate(std::move(templatePacket)); !result) {
    return printCliError(result.error());
  }
  manager.setSyncPattern(settings.syncPattern);
  manager.setSyncPatternEnable(settings.syncPatternEnable);
  manager.setAutoValidateEnable(false);

  std::vector<std::uint8_t> inputBytes;
  customConsole(appName, "reading data from " + input);
  {
    const auto result = ccsds::readBinaryFile(input);
    if (!result) return printCliError(result.error());
    inputBytes = result.value();
  }

  PacketStreamLayout layout;
  {
    const auto result = inspectPacketStream(inputBytes, settings.syncPatternEnable,
                                            settings.syncPattern, true);
    if (!result) return printCliError(result.error());
    layout = result.value();
  }
  if (layout.packets.empty()) {
    return printCliError(ccsds::Error{static_cast<ccsds::ErrorCode>(INVALID_INPUT_DATA),
                                   "Input does not begin with a complete CCSDS packet"});
  }

  const std::vector<std::uint8_t> packetPrefix(
    inputBytes.begin(),
    inputBytes.begin() + static_cast<std::ptrdiff_t>(layout.consumedBytes));
  const std::vector<std::uint8_t> trailing(
    inputBytes.begin() + static_cast<std::ptrdiff_t>(layout.consumedBytes),
    inputBytes.end());

  customConsole(appName,
                "decoding " + std::to_string(layout.packets.size())
                  + " packet(s) using "
                  + packetErrorControlModeName(manager.getTemplate().getPacketErrorControlMode())
                  + " packet error control");
  if (const auto result = manager.load(packetPrefix); !result) {
    return printCliError(result.error());
  }

  if (!trailing.empty()) {
    customConsole(appName,
                  "leaving " + std::to_string(trailing.size())
                    + " trailing byte(s) unconsumed", "WARN");
  }
  if (const auto it = args.find("trailing-output"); it != args.end()) {
    if (const auto result = ccsds::writeBinaryFile(trailing, it->second); !result) {
      return printCliError(result.error());
    }
  }

  if (args["verbose"] == "true") ccsds::printPackets(manager);

  manager.setAutoValidateEnable(settings.validationEnable);
  std::vector<std::uint8_t> outputData;
  {
    const auto result = manager.getApplicationDataBuffer();
    if (!result) return printCliError(result.error());
    outputData = result.value();
  }

  customConsole(appName, "writing data to " + output);
  if (const auto result = ccsds::writeBinaryFile(outputData, output); !result) {
    return printCliError(result.error());
  }

  const auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
    std::chrono::high_resolution_clock::now() - start);
  customConsole(appName, "execution time: " + std::to_string(duration.count()) + " [us]");
  customConsole(appName, "[ Exit code 0 ]");
  return 0;
}
