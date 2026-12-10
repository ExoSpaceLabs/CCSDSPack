# Examples

[Documentation index](README.md) | [Raw buffers](RAW_BUFFERS.md) | [Configuration](CONFIG.md) | [Validation](VALIDATION.md)

The installed examples are complete, runnable C++17 programs. The snippets below illustrate individual operations inside an application function; provide the relevant headers, input buffers and configured objects, and handle each Result before continuing.

## Installed-package integration

Follow the [installed example instructions](../example/README.md) to build and execute the examples with the exported CMake package.

## Packet and PUS construction

The [README quickstart](../README.md#c-quickstart) shows a checked generic Packet workflow. The [mission-tailoring guide](MISSION_TAILORING.md) explains PUS construction and parsing, including explicit PEC and time-tag selection. Runnable sources: [generic Packet](../example/basic_packet/main.cpp), [custom header](../example/custom_secondary_header/main.cpp), [PUS-C TC](../example/pus_c_telecommand/main.cpp), [PUS-C TM](../example/pus_c_telemetry/main.cpp).

## Caller-buffer numeric CUC (v2.2)

For high-rate or MCU-facing paths, C++17 can write basic numeric CUC
directly into caller-owned storage. Successful bounded encoding uses no heap allocation and delegates to the C11 codec. C++ error construction may allocate diagnostic strings; the direct C11 API uses explicit status codes.

<!-- docs-check: cpp_cuc -->
```cpp
#include <CCSDSTime.h>
#include <array>

int main() {
  const ccsds::time::CucConfiguration cfg{
    ccsds::time::Epoch::Ccsds1958Tai,
    ccsds::time::PFieldMode::Explicit, 4U, 2U
  };
  const ccsds::time::CucTime value{0x01020304U, 0xA0B0U};
  std::array<std::uint8_t, 7U> bytes{};
  const auto encoded = ccsds::time::serialize(
    value, cfg, bytes.data(), bytes.size());
  if (!encoded || encoded.value() != bytes.size()) return 1;

  const auto decoded = ccsds::time::deserialize(
    bytes.data(), encoded.value(), cfg);
  if (!decoded || decoded.value() != value) return 2;
  return 0;
}
```

The existing vector-returning `time::serialize(value, cfg)` and
vector-accepting `time::deserialize(bytes, cfg)` remain supported.
Both overload families share C11 validation, exact-size and P-field matching rules. See the [CUC compliance scope](PUS_CUC_COMPLIANCE.md#numeric-cuc-subset).

## PUS-C telemetry with CUC

```cpp
ccsds::pus::rev_c::TmTailoring tailoring;
tailoring.timestampPresent = true;
tailoring.cuc = {
  ccsds::time::Epoch::Ccsds1958Tai,
  ccsds::time::PFieldMode::Implicit,
  4, 0
};

ccsds::Packet packet;
packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
if (const auto r = packet.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TmHeader>(
        tailoring, 3, 25, 7, 0x1234, 2,
        ccsds::time::CucTime{0x01020304, 0})); !r)
  return r.error().code();
```

In v2.2, `TmSecondaryHeader::setTimestamp()` validates numeric values through the C11 CUC encoder using eight octets of stack storage. Validation failure preserves the installed timestamp.

## Transport parsing

Use the [raw-buffer guide](RAW_BUFFERS.md) for checked declared-size inspection and typed or generic bounded parsing. The installed [raw Packet](../example/raw_buffer_packet/main.cpp) and [raw Manager](../example/raw_buffer_manager/main.cpp) programs demonstrate the full transport workflow.

## Manager

```cpp
ccsds::Packet packetTemplate;
packetTemplate.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);
if (const auto r = packetTemplate.setPrimaryHeader(ccsds::PrimaryHeader{
      0U, 0U, 0U, 0x155U, ccsds::UNSEGMENTED, 0U, 0U}); !r)
  return r.error().code();
packetTemplate.setDataFieldSize(256);

ccsds::Manager sender;
if (const auto r = sender.setPacketTemplate(packetTemplate); !r)
  return r.error().code();
if (const auto r = sender.setApplicationData(payload, payloadSize); !r)
  return r.error().code();

const auto wire = sender.getPacketsBuffer();
if (!wire) return wire.error().code();
```

A PUS Manager uses the same pattern with the desired concrete PUS header installed in `packetTemplate`.

## Validation and configuration

The [validation guide](VALIDATION.md) provides named-check usage. Complete [Packet-template configurations](../example/config) accompany the examples; the [configuration reference](CONFIG.md) describes the keys and [CLI guide](CLI.md) shows how to use them.
