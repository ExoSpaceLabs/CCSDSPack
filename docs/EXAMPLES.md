# Examples

[Documentation index](README.md) | [Raw buffers](RAW_BUFFERS.md) | [Configuration](CONFIG.md) | [Validation](VALIDATION.md)

The installed examples are complete, runnable C++17 programs. The snippets below illustrate individual operations inside an application function; provide the relevant headers, input buffers and configured objects, and handle each Result before continuing.

## Installed-package integration

```cmake
find_package(CCSDSPack 2.1 CONFIG REQUIRED)
add_executable(example main.cpp)
target_link_libraries(example PRIVATE ccsdspack::CCSDSPack)
target_compile_features(example PRIVATE cxx_std_17)
```

The `example/` directory contains installed-package consumers for generic packets, custom secondary headers, PUS-C TC/TM, raw Packet parsing, and raw Manager ingestion. Linux and Windows CI build and execute the complete set.

## Packet and PUS construction

The [README quickstart](../README.md#c-quickstart) shows a checked generic Packet workflow. The [mission-tailoring guide](MISSION_TAILORING.md) explains PUS construction and parsing, including explicit PEC and time-tag selection. Runnable sources: [generic Packet](../example/basic_packet/main.cpp), [custom header](../example/custom_secondary_header/main.cpp), [PUS-C TC](../example/pus_c_telecommand/main.cpp), [PUS-C TM](../example/pus_c_telemetry/main.cpp).

## Caller-buffer numeric CUC (v2.2)

For high-rate or MCU-facing paths, C++17 can write basic numeric CUC
directly into caller-owned storage. Successful bounded encoding uses no heap allocation and delegates to the C11 codec. C++ error construction may allocate diagnostic strings; the direct C11 API uses explicit status codes.

```cpp
#include <CCSDSTime.h>
#include <array>

const ccsds::time::CucConfiguration cfg{
  ccsds::time::Epoch::Ccsds1958Tai,
  ccsds::time::PFieldMode::Explicit, 4U, 2U
};
std::array<std::uint8_t, 7U> bytes{};
const auto encoded = ccsds::time::serialize(
  {0x01020304U, 0xA0B0U}, cfg, bytes.data(), bytes.size());
if (!encoded) return encoded.error().code();

const auto decoded = ccsds::time::deserialize(
  bytes.data(), encoded.value(), cfg);
if (!decoded) return decoded.error().code();
```

The existing vector-returning `time::serialize(value, cfg)` and
vector-accepting `time::deserialize(bytes, cfg)` remain supported.
The two overload families preserve the same C11 validation, exact-size
and P-field matching rules; they differ only in data ownership and
error/return adaptation. Supported scope is CCSDS 301.0-B-4,
sections 3.2.1–3.2.2, basic numeric CUC (no extended P-field).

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

The PUS-A/C `TmSecondaryHeader::setTimestamp()` convenience API validates
time through the same C11 CUC encoder using an eight-octet stack buffer.
It does not construct a temporary CUC vector just to check whether the
numeric timestamp fits the configured epoch and field widths. On validation
failure the previously installed timestamp is left intact. Built-in PUS-A/C
TM wire serialization already delegates directly to C11 PUS TM codecs.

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

## Structured validation

```cpp
ccsds::Validator validator;
const auto report = validator.validate(packet);

if (report.failed(ccsds::ValidationCode::PusTailoring)) {
  handlePusTailoringFailure();
}
```

## Configuration

This example can be used as a template by the hosted encoder or decoder. The
decoder requires `validation_enable`; external sync framing is optional.

```ini
ccsds_packet_error_control:string=crc16
data_field_size:int=256
validation_enable:bool=true
sync_pattern_enable:bool=false
ccsds_version_number:int=0
ccsds_APID:int=0x123
ccsds_segmented:bool=false
define_secondary_header:bool=true
secondary_header_type:string=PUS:revC:TC
pus_service_type:uint=17
pus_service_subtype:uint=1
pus_acknowledgement_flags:uint=9
pus_source_id:uint=0x1234
```

See [`example/config`](../example/config) for complete configurations.
