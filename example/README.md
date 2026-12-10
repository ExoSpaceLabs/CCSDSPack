# CCSDSPack standalone examples

Each example consumes an installed CMake package built from the matching repository checkout. The development suite uses v2.2 implementation behavior (including stateless Manager readback); for v2.1.0 applications, use the examples from the v2.1.0 tag. The minimum package version in CMake remains 2.1 while development retains VERSION 2.1.0. Linking the installed target also verifies exported headers and package configuration.

From the **repository root**, build/install the library to a local prefix, then run the installed-package examples:

```bash
cmake -S . -B build
cmake --build build
cmake --install build --prefix "$PWD/build/install"

./example/build_examples.sh all "$PWD/build/install"
```

Build one example by directory name:

```bash
./example/build_examples.sh raw_buffer_packet "$PWD/build/install"
./example/build_examples.sh raw_buffer_manager "$PWD/build/install"
./example/build_examples.sh pus_c_telecommand "$PWD/build/install"
```

The installation-prefix argument is optional when `CCSDSPACK_PREFIX` or `CMAKE_PREFIX_PATH` already identifies the package. Builds are written under `build/examples/<selection>` by default; `CCSDSPACK_EXAMPLE_BUILD_DIR` overrides that root.

The PUS programs demonstrate secondary-header codecs with illustrative application bytes, not complete ECSS service-message payloads. Select mission-specific PEC, time and layout parameters before integrating a service.

Available examples:

- `basic_packet`: constructs and parses a generic CRC-free Space Packet with the vector API;
- `custom_secondary_header`: registers, serializes, and parses a mission-specific secondary header;
- `pus_c_telecommand`: constructs and parses a PUS-C telecommand using the concrete `rev_c::TcHeader` API;
- `pus_c_telemetry`: constructs and parses timestamped PUS-C telemetry with numeric CUC time;
- `raw_buffer_packet`: derives the declared packet size from six primary-header bytes and parses a pointer-plus-size receive buffer;
- `raw_buffer_manager`: uses raw buffers, validated segmentation/reassembly with modulo-16384 rollover, and const-reference Manager inspection.

The examples check literal wire encodings and reconstructed values through the installed public package. Linux and Windows CI build and execute the complete example set.

The `config/` directory contains complete Packet-template configurations for:

- generic CCSDS packets;
- PUS-A TC and TM;
- PUS-C TC;
- PUS-C TM with numeric CUC time and a timestamp-disabled library layout.

`pus_c_tm.cfg` demonstrates the CCSDS 1958 TAI epoch, an explicit P-field, four coarse octets, and two fine octets. `pus_c_tm_no_time.cfg` demonstrates the timestamp-disabled codec option. Select mission-specific time tagging and PEC using the [PUS/CUC compliance baseline](../docs/PUS_CUC_COMPLIANCE.md).

See [C11 packet inspection](../docs/C_API.md#parse-one-packet-without-copying), [numeric CUC](../docs/MISSION_TAILORING.md#caller-buffer-numeric-cuc-v22), [incremental receiver](../docs/STREAM_RECEIVER.md), [configuration](../docs/CONFIG.md) and [raw buffers](../docs/RAW_BUFFERS.md).
