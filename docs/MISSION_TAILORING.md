# CCSDSPack v2 PUS tailoring

## Purpose

CCSDSPack separates generic Space Packet policy from optional PUS secondary-header layout choices. This keeps packet-level concerns such as Packet Type and CRC policy independent from revision-specific PUS fields.

## Header identity

PUS identity belongs to the concrete secondary-header type:

| Wire layout | C++ type | Direction | Selector |
|---|---|---|---|
| PUS-A TC | `ccsds::pus::rev_a::TcHeader` | Telecommand | `PUS:revA:TC` |
| PUS-A TM | `ccsds::pus::rev_a::TmHeader` | Telemetry | `PUS:revA:TM` |
| PUS-C TC | `ccsds::pus::rev_c::TcHeader` | Telecommand | `PUS:revC:TC` |
| PUS-C TM | `ccsds::pus::rev_c::TmHeader` | Telemetry | `PUS:revC:TM` |

Installing a directional secondary header synchronizes the CCSDS Packet Type and Secondary Header Flag. Custom secondary headers are direction-neutral by default and may override `getDirection()` when their own format has an intrinsic direction.

## Packet policy

Configure PEC on the enclosing `Packet` as described in the [Space Packet profile](CCSDS_133_0_B_2_PROFILE.md#packet-error-control). Select the mission's checksum, time tagging and padding according to the [PUS/CUC compliance baseline](PUS_CUC_COMPLIANCE.md#normative-versus-codec-tailoring-boundary).

## Construct a telecommand

This function-body fragment constructs a PUS-C telecommand for a mission using the default CRC16 parameters. The application supplies the service-specific payload.

```cpp
ccsds::Packet packet;
packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
if (const auto r = packet.setPrimaryHeader(ccsds::PrimaryHeader{
      0U, 1U, 0U, 0x123U, ccsds::UNSEGMENTED, 0U, 0U}); !r)
  return r.error().code();
if (const auto r = packet.setSecondaryHeader(
      std::make_shared<ccsds::pus::rev_c::TcHeader>(
        17U, 1U, 0x1234U, 0x09U)); !r)
  return r.error().code();
```

`rev_c::TcHeader` identifies PUS-C Telecommand directly. PUS-C TC source ID and PUS-C TM destination ID use the fixed two-octet widths of the supported layout.

## Direction-specific tailoring

### PUS-A TC

```cpp
ccsds::pus::rev_a::TcTailoring tailoring;
tailoring.sourceIdOctets = 1;
tailoring.secondaryHeaderSpareOctets = 1;
```

Supported PUS-A identifier widths are 0, 1, 2, or 4 octets.

### PUS-A TM

```cpp
ccsds::pus::rev_a::TmTailoring tailoring;
tailoring.destinationIdOctets = 1;
tailoring.packetSubcounterPresent = true;
tailoring.secondaryHeaderSpareOctets = 0;
```

PUS-A TM tailoring can also enable a numeric CUC timestamp.

### PUS-C TC

```cpp
ccsds::pus::rev_c::TcTailoring tailoring;
tailoring.secondaryHeaderSpareOctets = 1;
```

### PUS-C TM

```cpp
ccsds::pus::rev_c::TmTailoring tailoring;
tailoring.timestampPresent = true;
tailoring.cuc = {
  ccsds::time::Epoch::Ccsds1958Tai,
  ccsds::time::PFieldMode::Explicit,
  4,
  2
};
```

The library also supports a timestamp-disabled PUS-C TM layout (`timestampPresent = false`, the codec default). Select the time-tagged layout for ordinary ECSS PUS-C telemetry as described in the compliance baseline.

## Numeric CUC time

TM tailoring can store a `ccsds::time::CucTime` numeric coarse/fine counter. The supported subset provides:

- 1–4 coarse-time octets;
- 0–3 fine-time octets;
- CCSDS 1958 TAI or agency-defined epoch metadata;
- implicit or explicit basic one-octet P-field;
- network-byte-order encoding and exact P-field validation.

The application supplies epoch metadata, numeric time values and mission time correlation. See [CUC scope](PUS_CUC_COMPLIANCE.md#numeric-cuc-subset).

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

## Parsing

Select the same PEC mode, CRC parameters and header layout used by the sender. The following function-body fragment receives PUS-C telemetry with the explicit CUC tailoring defined above, default CRC16 parameters and an application-provided `wire` buffer:

```cpp
ccsds::Packet packet;
packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
const auto parsed =
  packet.deserialize<ccsds::pus::rev_c::TmHeader>(wire, tailoring);
if (!parsed) return parsed.error().code();
```

Alternatively, install a concrete header constructed with the same tailoring using `setSecondaryHeader()` before calling `deserialize()`. See [raw buffers](RAW_BUFFERS.md) for pointer-based parsing.

## Manager and validation

Use the configured Packet as the Manager template for one packet stream. [Structured validation](VALIDATION.md) checks the selected header contract and packet policy.

## Configuration

Hosted configuration selects a concrete PUS identity through `secondary_header_type`, for example:

```ini
secondary_header_type:string=PUS:revC:TM
```

Optional configuration keys then apply only to the selected header's supported tailoring and packet fields. See [CONFIG.md](CONFIG.md).
