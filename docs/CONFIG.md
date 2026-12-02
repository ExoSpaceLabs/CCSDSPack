<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# Configuration file

[Main README](../README.md) | [PUS tailoring](MISSION_TAILORING.md) | [CLI](CLI.md)

Hosted CCSDSPack configuration files use one typed entry per line:

```ini
<key>:<type>=<value>
```

Lines beginning with `#` are comments. The parser is `ccsds::Config`; configuration parsing is excluded from `CCSDS_MCU` builds.

The schema mirrors the runtime ownership model: generic packet policy configures `ccsds::Packet`, while `secondary_header_type` identifies a concrete secondary header and optional PUS keys configure only its supported fields/tailoring. `ccsds::Config` parses typed keys generically: it can retain an unknown, syntactically valid key without the Packet or CLI ever consuming it. An unrecognized key is therefore **not necessarily rejected**. Use the documented keys below.

## Value types

| Type | Meaning |
|---|---|
| `bool` | `true`, `false`, `1`, or `0` |
| `int` | Signed 32-bit decimal or hexadecimal integer |
| `uint` | Unsigned 64-bit decimal or hexadecimal integer |
| `float` | Floating-point value |
| `string` | Text, optionally quoted |
| `bytes` | Comma-separated octets, e.g. `[0x01, 2, 255]` |

## Generic Packet configuration

```ini
ccsds_packet_error_control:string=crc16
data_field_size:int=1024
ccsds_version_number:int=0
ccsds_type:bool=false
ccsds_APID:int=0x123
ccsds_segmented:bool=false
define_secondary_header:bool=false
```

| Key | Required | Constraint |
|---|---:|---|
| `ccsds_packet_error_control` | optional | `crc16` or `none`; default `crc16` |
| `data_field_size` | optional | content capacity `0..65535` |
| `ccsds_version_number` | yes | `0` |
| `ccsds_type` | for direction-neutral packets | `false` TM, `true` TC |
| `ccsds_APID` | yes | `0..2047` |
| `ccsds_segmented` | yes | initial segmented/unsegmented template state |
| `define_secondary_header` | optional | default `false` |
| `secondary_header_type` | when enabled | canonical PUS selector or registered custom type |
| `application_data` | optional | initial application or Idle Packet data |

The Secondary Header Flag is derived from the installed secondary-header object.
`data_field_size` is the C++ *secondary-header + application-data content
capacity* (0..65,535 octets), not a claim that the full wire field is legal
under every CRC policy. The CCSDS 16-bit Packet Data Length field encodes
**1..65,536 octets including the optional CRC16 trailer**. With packet error
control disabled the existing C++ limit is 65,535 content octets; with CRC16
enabled at most 65,534 content octets can fit on the wire. The C11 codec
supports the full legal 65,536-octet wire data-field range. The C++ subset
is intentional for v2.2; attempts to exceed either C++ capacity or CCSDS
wire representation return errors without truncating Packet Data Length.
See [CCSDS 133.0-B-2 profile](CCSDS_133_0_B_2_PROFILE.md) and
[v2.2 audit A-12](V2_2_ARCHITECTURE_AUDIT.md).

`Packet::loadFromConfig()` and `Packet::loadFromConfigFile()` stage changes and only replace the live Packet after all requested values, PUS tailoring, content capacity and Idle Packet policy checks succeed. On any failure, existing packet fields, installed secondary header, application data, CRC policy and previously finalized wire state remain unchanged. Configuration loading is a hosted-only operation and does not invoke custom secondary-header update callbacks.

## PUS identity

A PUS configuration selects one concrete header:

```ini
define_secondary_header:bool=true
secondary_header_type:string=PUS:revC:TC
```

| Selector | Concrete class | Direction |
|---|---|---|
| `PUS:revA:TC` | `ccsds::pus::rev_a::TcHeader` | Telecommand |
| `PUS:revA:TM` | `ccsds::pus::rev_a::TmHeader` | Telemetry |
| `PUS:revC:TC` | `ccsds::pus::rev_c::TcHeader` | Telecommand |
| `PUS:revC:TM` | `ccsds::pus::rev_c::TmHeader` | Telemetry |

For a directional PUS header, `ccsds_type` may be omitted. If supplied, it must agree with the concrete direction.

Common packet fields:

| Key | Constraint |
|---|---|
| `secondary_header_spare_octets` | optional `0..255`, encoded as zero bytes |
| `pus_service_type` | `0..255` |
| `pus_service_subtype` | `0..255` |

## Telecommand fields

| Key | Applies to | Constraint |
|---|---|---|
| `pus_source_id_octets` | PUS-A TC | `0`, `1`, `2`, or `4` |
| `pus_acknowledgement_flags` | PUS-A/C TC | `0..15` |
| `pus_source_id` | PUS-A/C TC | must fit active width |

PUS-C TC source ID width is fixed at two octets.

## Telemetry fields

| Key | Applies to | Constraint |
|---|---|---|
| `pus_destination_id_octets` | PUS-A TM | `0`, `1`, `2`, or `4` |
| `pus_a_tm_packet_subcounter_present` | PUS-A TM | optional boolean tailoring |
| `pus_packet_subcounter` | PUS-A TM | `0..255` when present |
| `pus_message_type_counter` | PUS-C TM | `0..65535` |
| `pus_time_reference_status` | PUS-C TM | `0..15` |
| `pus_destination_id` | PUS-A/C TM | must fit active width |
| `pus_time_format` | PUS-A/C TM | `none` or `cuc` |

PUS-C TM destination ID width is fixed at two octets.

## CUC telemetry time

```ini
pus_time_format:string=cuc
pus_time_epoch:string=ccsds-1958-tai
pus_time_p_field:string=explicit
pus_time_coarse_octets:int=4
pus_time_fine_octets:int=2
pus_time_coarse:uint=0x01020304
pus_time_fine:uint=0xA0B0
```

| Key | Constraint |
|---|---|
| `pus_time_epoch` | `ccsds-1958-tai` or `agency-defined` |
| `pus_time_p_field` | `implicit` or `explicit` |
| `pus_time_coarse_octets` | `1..4` |
| `pus_time_fine_octets` | `0..3` |
| `pus_time_coarse` | must fit configured coarse width |
| `pus_time_fine` | must fit configured fine width |

## Command-line stream controls

These keys are consumed by the **hosted CLI applications**, not by
`Packet::loadFromConfig()` itself. They should be included in a configuration
intended for `ccsds_decoder`:

```ini
validation_enable:bool=true
sync_pattern_enable:bool=false
# sync_pattern:int=0x1ACFFC1D
```

| Key | Used by | Requirement / behavior |
|---|---|---|
| `validation_enable` | decoder | **Required** `bool`. Enables/disables the Manager's packet and sequence validation during application-data reconstruction. Packet framing and CRC checks remain active when disabled. |
| `sync_pattern_enable` | encoder, decoder, validator | Optional `bool`, defaults to `false`. When enabled, a four-octet synchronization marker precedes each Space Packet in the external stream. |
| `sync_pattern` | encoder, decoder, validator | Optional signed `int` holding the 32-bit marker bit pattern; default `0x1ACFFC1D` if enabled but omitted. Encoder and consumers must agree. |

`ccsds_encoder` and `ccsds_validator` do not require `validation_enable`.
The validator runs its own structured checks. `ccsds_decoder` requires this
key even if the application only wants byte reassembly. The Manager's optional
four-octet synchronization marker is **not part of the CCSDS Space Packet PDU**.

`ccsds_secondary_header_flag` is a retired configuration key. It does not
select or enable a secondary header; use `define_secondary_header` and
`secondary_header_type`. The flag on the packet itself is derived from the
installed secondary-header object.

See [CLI.md](CLI.md) for command-line switches and parsing behavior.

## Packet error control

`ccsds_packet_error_control` configures the enclosing Packet independently of the selected secondary-header type. In `crc16` mode the CCSDSPack CRC16 trailer is appended at Packet level. This configuration key selects only `crc16` or `none`; custom CRC polynomial, initial register and final XOR values must be configured through `Packet::setCrcConfig()` or the relevant C11 API, not through this key.

## Idle Packets

APID `0x7FF` identifies Idle Packets. A valid Idle Packet configuration has no secondary header and provides non-empty mission-defined `application_data`. CCSDSPack validates the structure, not the fill pattern.

Complete configurations are maintained under [`example/config`](../example/config).

Upgrade-specific configuration-key mapping is documented in [MIGRATION_V1_TO_V2.md](MIGRATION_V1_TO_V2.md).
