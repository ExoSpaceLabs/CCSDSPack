<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

<div align="center">
  <img alt="CCSDSPack logo" src="docs/imgs/Logo.png" width="400" />
</div>

# CCSDSPack

[ExoSpaceLabs](https://github.com/ExoSpaceLabs) · [Documentation](docs/README.md) · [Released API reference](https://exospacelabs.github.io/CCSDSPack/html/) · [Releases](https://github.com/ExoSpaceLabs/CCSDSPack/releases)

CCSDSPack is a C11/C++17 library for CCSDS Space Packet construction, serialization, parsing, validation and stream processing. An allocation-free C11 protocol core provides caller-owned buffer interfaces; the optional C++17 layer provides owning Packet and Manager objects, typed secondary headers and convenient application interfaces.

## Project status

This checkout contains v2.2.0, including incremental C11 stream reception, consolidated protocol validation and improved C++ ownership paths. The [release catalogue](https://github.com/ExoSpaceLabs/CCSDSPack/releases) identifies published versions; the [development roadmap](docs/V2_2_ROADMAP.md) tracks qualification.

| Branch | Linux | Windows | Robustness |
| --- | --- | --- | --- |
| Release (`main`) | [![Linux](https://img.shields.io/github/actions/workflow/status/ExoSpaceLabs/CCSDSPack/linux.yml?branch=main)](https://github.com/ExoSpaceLabs/CCSDSPack/actions/workflows/linux.yml) | [![Windows](https://img.shields.io/github/actions/workflow/status/ExoSpaceLabs/CCSDSPack/windows.yml?branch=main)](https://github.com/ExoSpaceLabs/CCSDSPack/actions/workflows/windows.yml) | [![Robustness](https://img.shields.io/github/actions/workflow/status/ExoSpaceLabs/CCSDSPack/robustness.yml?branch=main)](https://github.com/ExoSpaceLabs/CCSDSPack/actions/workflows/robustness.yml) |
| Integration (`develop`) | ![Linux](https://img.shields.io/github/actions/workflow/status/ExoSpaceLabs/CCSDSPack/linux.yml?branch=develop) | ![Windows](https://img.shields.io/github/actions/workflow/status/ExoSpaceLabs/CCSDSPack/windows.yml?branch=develop) | ![Robustness](https://img.shields.io/github/actions/workflow/status/ExoSpaceLabs/CCSDSPack/robustness.yml?branch=develop) |

## Capabilities

- **Space Packets:** six-octet primary header, APID and Idle Packet handling, packet length, segmentation and modulo-16384 sequence counting.
- **Secondary headers:** PUS-A and PUS-C telecommand/telemetry codecs, mission tailoring and extensible C++ custom headers.
- **Time:** basic numeric CUC with implicit or explicit P-field and configurable coarse/fine widths.
- **Packet error control:** optional CRC16 with configurable parameters; CRC-16/CCITT-FALSE is the default.
- **Processing:** bounded transactional parsing, structured validation, segmentation/reassembly and external synchronization framing.
- **Integration:** hosted C and C++ packages, C-only builds, bare-metal static libraries, configuration and command-line tools.

The protocol core is the wire-format authority. The C++ layer manages object ownership and may allocate; the C11 layer uses caller-provided storage. See [architecture](docs/ARCHITECTURE.md).

## Space Packet model

![CCSDSPack Space Packet layout](docs/imgs/ccsdsPacket.drawio.png)

*Original packet illustration ([editable draw.io source](docs/imgs/ccsdsPacket.drawio)); field widths are indicated by their labels, not by scale. The illustrated spare is optional mission-specific content, not a separately defined CCSDS field. The CRC16 trailer, when selected, lies inside the Packet Data Field. The 14-bit sequence-count field may instead represent a TC Packet Name.*

| Primary header (6 octets) | Packet Data Field (1–65,536 octets) |
| --- | --- |
| Packet Identification (16 bits), Sequence Control (16 bits), Packet Data Length (16 bits) | Optional secondary header, user data, optional library-selected CRC16 trailer |

Primary-header fields: Version (3), Type (1), Secondary Header Flag (1), APID (11), Sequence Flags (2), Sequence Count / TC Packet Name (14), Packet Data Length (16), in bits. Packet Data Length is the number of octets following the primary header minus one. Mission-specific spare fields belong to their configured layout; they are not a separate generic Space Packet field.

The Space Packet consists of a six-octet primary header followed by the Packet Data Field. The C11 codec supports the full 1–65,536 octet wire data-field range. The owning C++ API supports up to 65,535 secondary-header/application octets without CRC16, or 65,534 with CRC16. The optional two-octet CRC trailer contributes to the wire data-field length.

See the [Space Packet profile](docs/CCSDS_133_0_B_2_PROFILE.md) for field definitions, capacity and sequence-processing contracts.

## Build and install

Requirements: CMake 3.16+, a C11 compiler and, for the optional C++ layer, a C++17 compiler. From the root of your selected CCSDSPack checkout, build and install:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix "$PWD/build/install"
```

Clone the repository at the approved release tag or exact development revision corresponding to the desired API. For a standalone C11 build, configure with `-DCCSDSPACK_BUILD_CPP=OFF`. For bare-metal targets, configure `CCSDSPACK_BUILD_MCU=ON` with the appropriate toolchain and compiler flags.

Installed CMake targets:

```cmake
find_package(CCSDSPack 2.2 CONFIG REQUIRED)
target_link_libraries(c_app PRIVATE ccsdspack::c)
target_link_libraries(cpp_app PRIVATE ccsdspack::CCSDSPack)
target_compile_features(cpp_app PRIVATE cxx_std_17)
```

Choose the target corresponding to the application language. The [package guide](docs/PACKAGES.md) and [cross-build guide](docs/CROSSBUILD.md) describe the available build profiles.

## C++ quickstart

Construct and parse a generic Space Packet with an explicitly selected CRC policy:

<!-- docs-check: cpp_packet -->
```cpp
#include <CCSDSPack.h>

int main() {
  ccsds::Packet packet;
  packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
  if (!packet.setPrimaryHeader(ccsds::PrimaryHeader{
        0U, 0U, 0U, 0x123U, ccsds::UNSEGMENTED, 42U, 0U})) return 1;
  if (!packet.setApplicationData({0x10U, 0x20U, 0x30U})) return 2;

  const auto wire = packet.serialize();
  if (!wire) return 3;

  ccsds::Packet decoded;
  decoded.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
  const auto consumed = decoded.deserializeBounded(wire.value());
  if (!consumed || consumed.value() != wire.value().size()) return 4;
  return 0;
}
```

The [installed-package example](example/basic_packet/main.cpp) also checks decoded field values and reports operation errors. Build and run the complete example suite using the [example instructions](example/README.md).

C applications include `<ccsdspack/c/ccsdspack.h>` and use the explicit status-returning interfaces in the [C11 API guide](docs/C_API.md), including a complete packet-view example.

## Documentation

Use the [documentation index](docs/README.md) for API, mission configuration, integration and qualification guides. Runnable programs and configuration templates are in the [example catalogue](example/README.md).

## Standards

The implemented profiles target CCSDS 133.0-B-2 EC2 (Space Packets), ECSS-E-70-41A (PUS-A), ECSS-E-ST-70-41C (PUS-C) and CCSDS 301.0-B-4 EC1 (basic CUC). Mission configuration determines the applicable PUS layout, time tagging and packet error control.

The [compliance statement](COMPLIANCE.md), [CCSDS matrix](CCSDS_COMPLIANCE.md) and [PUS/CUC baseline](docs/PUS_CUC_COMPLIANCE.md) define the supported requirements, mission-dependent choices and scope exclusions.

## Contributing and license

See [CONTRIBUTING.md](CONTRIBUTING.md) for development and release control. CCSDSPack is licensed under Apache-2.0; see [LICENSE](LICENSE) and [Notice.md](Notice.md).
