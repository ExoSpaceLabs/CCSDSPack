// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

/** @file exec_encoder.cpp @brief Command-line encoder for CCSDS Space Packet streams. */

#include <chrono>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "CCSDSPack.h"
#include "exec_utils.h"

namespace {
void printHelp() {
  std::cout
    << "Usage: ccsds_encoder [OPTIONS]\n"
    << "Encode one input file into one or more CCSDS Space Packets.\n\n"
    << "Mandatory parameters:\n"
    << "  -i, --input <filename>                 Input application-data file\n"
    << "  -o, --output <filename>                Output packet-stream file\n"
    << "  -c, --config <filename>                Packet template configuration\n\n"
    << "Optional parameters:\n"
    << "  -e, --packet-error-control <mode>      crc16 or none; overrides config\n"
    << "                                           (default: config, otherwise crc16)\n"
    << "  -v, --verbose                         Print generated packet information\n"
    << "  -h, --help                            Show this help message\n\n"
    << "The configuration file defines the packet template, data-field capacity,\n"
    << "and optional synchronization marker. Packet Data Length and CRC16 are\n"
    << "calculated by the packet serializer.\n";
}

ccsds::ResultBool configureManagerFraming(ccsds::Manager &manager, const ccsds::Config &cfg) {
  if (!cfg.isKey("sync_pattern_enable")) return true;

  bool enabled = manager.getSyncPatternEnable();
  auto pattern = manager.getSyncPattern();
  FORWARD_RESULT(readCliFraming(cfg, enabled, pattern));
  manager.setSyncPatternEnable(enabled);
  manager.setSyncPattern(pattern);
  return true;
}
}

int main(const int argc, char *argv[]) {
  const std::string appName = "ccsds_encoder";
  std::unordered_map<std::string, std::string> allowed{
    {"h", "help"}, {"v", "verbose"}, {"i", "input"},
    {"o", "output"}, {"c", "config"}, {"e", "packet-error-control"}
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
    printHelp();
    return 0;
  }

  std::string input;
  std::string output;
  std::string configFile;
  {
    auto result = requireCliPath(args, "input", "Input file");
    if (!result) { printHelp(); return printCliError(result.error()); }
    input = result.value();
  }
  {
    auto result = requireCliPath(args, "output", "Output file");
    if (!result) { printHelp(); return printCliError(result.error()); }
    output = result.value();
  }
  {
    auto result = requireCliPath(args, "config", "Configuration file");
    if (!result) { printHelp(); return printCliError(result.error()); }
    configFile = result.value();
  }

  if (const auto result = checkCliFile(input, "Input file"); !result)
    return printCliError(result.error());
  if (const auto result = checkCliFile(configFile, "Configuration file"); !result)
    return printCliError(result.error());

  customConsole(appName, "reading CCSDS configuration file: " + configFile);
  ccsds::Config cfg;
  if (const auto result = cfg.load(configFile); !result) return printCliError(result.error());

  ccsds::Packet templatePacket;
  if (const auto result = configureCliTemplate(templatePacket, cfg, args); !result) {
    return printCliError(result.error());
  }

  ccsds::Manager manager;
  if (const auto result = manager.setPacketTemplate(std::move(templatePacket)); !result) {
    return printCliError(result.error());
  }
  if (const auto result = configureManagerFraming(manager, cfg); !result) {
    return printCliError(result.error());
  }

  customConsole(appName,
                std::string("packet error control: ")
                  + packetErrorControlModeName(manager.getTemplate().getPacketErrorControlMode()));

  std::vector<std::uint8_t> inputBytes;
  customConsole(appName, "reading data from " + input);
  {
    const auto result = ccsds::readBinaryFile(input);
    if (!result) return printCliError(result.error());
    inputBytes = result.value();
  }

  if (manager.getTemplate().getPrimaryHeader().getSequenceFlags() == ccsds::UNSEGMENTED
      && inputBytes.size() > manager.getDataFieldSize()) {
    return printCliError(ccsds::Error{
      static_cast<ccsds::ErrorCode>(INVALID_INPUT_DATA),
      "Input contains " + std::to_string(inputBytes.size())
        + " bytes, exceeding the unsegmented packet capacity of "
        + std::to_string(manager.getDataFieldSize())});
  }

  customConsole(appName, "generating CCSDS packets using input data");
  if (const auto result = manager.setApplicationData(inputBytes); !result) {
    return printCliError(result.error());
  }

  if (args["verbose"] == "true") ccsds::printPackets(manager);

  const auto packets = manager.getPacketsBuffer();
  if (!packets) return printCliError(packets.error());

  customConsole(appName, "writing data to " + output);
  if (const auto result = ccsds::writeBinaryFile(packets.value(), output); !result) {
    return printCliError(result.error());
  }

  const auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
    std::chrono::high_resolution_clock::now() - start);
  customConsole(appName, "execution time: " + std::to_string(duration.count()) + " [us]");
  customConsole(appName, "[ Exit code 0 ]");
  return 0;
}
