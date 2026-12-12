<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDS 133.0-B-2 EC2 Space Packet PDU profile

[Main README](../README.md) | [Compliance matrix](../CCSDS_COMPLIANCE.md) | [Structured validation](VALIDATION.md)

## Normative baseline

CCSDSPack targets **CCSDS 133.0-B-2, Issue 2, June 2020, including Editorial Change 2 of September 2024** for its supported Space Packet PDU profile.

The claim covers packet construction, checked serialization, bounded transactional parsing, inspection, sequence-count handling, segmentation support, structured validation, and Manager stream handling for the implemented PDU profile. It does not claim a complete Space Packet Protocol entity, complete abstract service interfaces, transfer frames, routing, COP-1, CFDP, or a completed PICS.

## Primary header

CCSDSPack implements the fixed six-octet primary header:

- Packet Version Number: 3 bits, required to be `000`;
- Packet Type: 1 bit, telemetry `0` or telecommand `1`;
- Secondary Header Flag: 1 bit;
- APID: 11 bits;
- Sequence Flags: 2 bits;
- Packet Sequence Count or TC Packet Name: 14 bits;
- Packet Data Length: 16 bits.

A directional secondary header exposes `ccsds::PacketDirection`. Installing such a header synchronizes Packet Type with the header direction. Direction-neutral custom headers leave Packet Type under caller control.

## APID and Idle Packets

The complete APID range `0..2047` is supported. APID `0x7FF` identifies an Idle Packet. A valid Idle Packet has no secondary header and contains at least one octet of mission-defined idle user data. CCSDSPack validates these structural conditions but does not define the mission fill pattern.

## Sequence control

Sequence Flags use the CCSDS values:

| Bits | Meaning |
|---|---|
| `00` | continuing segment |
| `01` | first segment |
| `10` | last segment |
| `11` | unsegmented packet |

The library's Manager and stateful Validator implement the Packet Sequence Count interpretation. Automatic sequencing advances once per generated packet and wraps modulo 16384. CCSDS 133.0-B-2 EC2 §4.1.3.4.3 permits a TC Packet Name as an alternative 14-bit interpretation; applications using names supply the field value and apply their own name semantics. Abstract Octet String service handling is outside the profile; §4.1.3.4.2.3 requires unsegmented flags for that service.

## Packet Data Length and size

Packet Data Length is:

```text
number of octets following the six-octet primary header - 1
```

Therefore:

```text
total packet size = 6 + Packet Data Length + 1
```

CCSDS 133.0-B-2 EC2 §§4.1.3.5 and 4.1.4.1 define a 1–65,536 octet Packet Data Field, or 7–65,542 octets including the primary header. The C11 codec supports the full wire range. The owning C++ DataField uses a `uint16_t` content capacity; v2.2 bounds content (secondary header plus application data) as follows:

| PEC mode | Maximum C11 content | Maximum C++ content |
| --- | ---: | ---: |
| None | 65,536 | 65,535 |
| CRC16 | 65,534 | 65,534 |

`Packet::getSerializedSize()` computes the current object's size as `std::size_t`; checked finalization/serialization establishes wire validity. The compatibility accessor `getFullPacketLength()` saturates at `UINT16_MAX`.

## Secondary headers

CCSDSPack supports:

- opaque `BufferHeader` bytes;
- user-registered custom secondary-header classes;
- `ccsds::pus::rev_a::TcHeader` and `TmHeader`;
- `ccsds::pus::rev_c::TcHeader` and `TmHeader`.

Concrete PUS types own revision and direction. Optional wire-layout choices are held by direction-specific tailoring structs. PUS-C TC source ID and TM destination ID are fixed at two octets; PUS-A exposes the applicable optional identifier widths.

See [PUS tailoring](MISSION_TAILORING.md).

## Packet error control

CCSDS 133.0-B-2 defines the Space Packet as the Primary Header plus Packet Data Field; it does not define a third standardized packet error-control field.

CCSDSPack therefore treats error control as explicit Packet-level policy:

- `PacketErrorControlMode::None`: no trailer is reserved;
- `PacketErrorControlMode::CRC16`: the final two Packet Data Field octets contain a CRC16 calculated with the selected parameters (default CRC-16/CCITT-FALSE).

In CRC16 mode the trailer contributes to Packet Data Length, is encoded most-significant byte first, and is excluded from its own CRC calculation. The CRC covers the six-byte primary header, secondary-header bytes, and application data. Configure matching mode and CRC parameters at both endpoints. C++ `Packet::setCrcConfig()` selects polynomial, initial register and final XOR; the C APIs accept `ccsds_crc16_config_t`. Parsing validates the selected CRC mode transactionally.

## Bounded parsing

`deserializeBounded()`:

- validates the six-byte primary header and Packet Version Number;
- derives the exact packet boundary from Packet Data Length;
- rejects truncated bodies;
- validates CRC16 when enabled;
- parses the supplied secondary-header schema;
- returns the number of consumed octets;
- does not absorb following packets or unrelated trailing bytes;
- commits decoded state only after the operation succeeds.

For PUS, the schema can be supplied by a preinstalled concrete header, typed `Packet::deserialize<HeaderT>()`, a typed raw-buffer overload, or a canonical runtime selector.

## Manager stream model

One `ccsds::Manager` represents one complete Packet Identification value and one Packet Sequence Count stream. Its Packet template carries:

- Packet Version Number;
- Packet Type;
- Secondary Header Flag/secondary-header object;
- APID;
- packet-level error-control mode;
- concrete secondary-header type and optional tailoring.

Sequence Flags, Packet Sequence Count, Packet Data Length, and application data vary across generated packets. Applications managing multiple identifiers use multiple Manager instances or independent Packet objects.

The optional Manager synchronization pattern is external stream framing and is not part of the CCSDS Space Packet PDU.

## Structured validation

`ccsds::Validator` returns a fixed-capacity `ValidationReport` containing named checks. Generic checks cover primary-header/version, Packet Data Length, CRC16 when enabled, secondary-header presence/direction, segmentation, sequence continuity, Packet Identification, template PEC, and template secondary-header contract.

PUS checks cover concrete revision/direction, Packet Type, tailoring, encoded size, reserved/version bits, spare fields, acknowledgement/source ID, destination ID, PUS-A TM packet subcounter state, PUS-C TM time-reference status, and active CUC timestamp fit.

See [VALIDATION.md](VALIDATION.md).

## Conformance evidence

The [CCSDS compliance matrix](../CCSDS_COMPLIANCE.md) traces the supported requirements to independent tests. See [hardware validation](V2_HARDWARE_VALIDATION.md) for exact-source v2.2.0 physical qualification and archived earlier evidence; see the [roadmap](V2_2_ROADMAP.md) for the release qualification record.
