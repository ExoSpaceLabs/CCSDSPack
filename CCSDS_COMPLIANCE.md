<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDSPack v2 CCSDS Space Packet compliance matrix

## Status

This document records the release-facing CCSDS Space Packet traceability for v2.1.0. It is read together with `COMPLIANCE.md`, `docs/CCSDS_133_0_B_2_PROFILE.md`, `docs/MISSION_TAILORING.md`, `docs/VALIDATION.md`, `docs/PUS_C_EVIDENCE.md`, `docs/VALIDATION_EVIDENCE.md`, and `docs/ROBUSTNESS.md`.

The presence of an API or an internal round trip is not treated as conformance evidence by itself. Supported areas are tied to focused semantic tests, independently fixed vectors, structured negative fixtures, or integration/robustness evidence.

## Normative baseline

| Area | Baseline | Implemented scope |
|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2 Issue 2, June 2020, including Editorial Change 2, September 2024 | Space Packet PDU construction, checked serialization, bounded parsing, structured validation, segmentation/sequence handling, and stream management |
| Packet Utilisation Standard | ECSS-E-70-41A and ECSS-E-ST-70-41C | Supported PUS-A/PUS-C TC/TM secondary-header layouts |
| CCSDS time code | CCSDS 301.0-B-4 | Supported basic numeric CUC subset |

## Claim boundary

The v2.1.0 claim covers the implemented Space Packet PDU and the library behavior required to create, serialize, parse, inspect, validate, segment, and manage those packets.

Complete abstract Packet/Octet String service primitives, lower-layer packet transfer, network routing, transfer frames, virtual channels, COP-1, CFDP, transport bindings, complete PUS services, and a completed system-level PICS remain outside scope.

The optional CCSDSPack CRC16 trailer is an external Packet-level convention encoded inside the Packet Data Field and is not defined by CCSDS 133.0-B-2 as a third top-level field.

## Traceability status

| Area | Classification | Status | Evidence |
|---|---|---|---|
| Six-octet primary header | Direct | Implemented | primary-header field/range tests, independent vectors, declared-size fuzz target |
| Packet Version Number `000` | Direct | Implemented | construction/configuration/parser negatives and structured `PacketVersion` fixture |
| TM/TC Packet Type | Direct | Implemented | primary-header tests and directional secondary-header consistency fixtures |
| 11-bit APID / Idle APID | Direct | Implemented | APID range, Idle positive/negative tests |
| Sequence Flags / 14-bit count | Direct | Implemented | segmentation, continuity, rollover tests |
| Packet Data Length | Direct | Implemented | independent vectors, min/max/overflow/bounded-parse tests, Packet fuzz target |
| Optional secondary header | Direct/mission-tailored | Implemented | opaque/custom/PUS header tests and explicit flag/object mismatch fixture |
| User data field | Direct | Implemented | application-data and bounded-parser tests |
| Packet assembly | Implemented subset | Implemented | Packet/Manager generation and segmentation tests |
| Packet extraction | Implemented subset | Implemented | transactional bounded parser, Manager load tests, raw Packet fuzz target |
| Lower-layer transfer/reception | Outside library | Not applicable | documented scope boundary |
| Maximum packet size | Direct / C++ subset | Full C11 wire range; bounded C++ capacity | 65,542-octet C11 boundary and C++ last-valid/first-invalid tests (#208); see PDU profile |
| PUS-A TC/TM headers | Supported ECSS subset | Implemented | fixed vectors, round trips, tailoring/negative tests, typed PUS fuzz path |
| PUS-C TC/TM headers | Supported ECSS subset | Implemented | fixed vectors, full `0x0..0xF` TC acknowledgement matrix, round trips, reserved/direction/tailoring negatives, typed PUS fuzz path |
| Basic numeric CUC | Supported CCSDS subset | Implemented | explicit/implicit P-field vectors, width/overflow negatives, CUC fuzz target |
| Structured validation | Library invariant | Implemented | all 26 public `ValidationCode` values traced in `docs/VALIDATION_EVIDENCE.md` |
| Memory/UB robustness | Release hardening | Implemented | dedicated Clang ASan and UBSan regression jobs plus bounded libFuzzer smoke CI |

## Core Space Packet invariants

- the primary header is exactly six octets;
- Packet Data Length equals the number of following octets minus one;
- the C11 wire packet size is 7 through 65,542 octets; v2.2 owning C++ content capacity is 65,535 octets without CRC or 65,534 with CRC;
- parsing derives one exact packet boundary from Packet Data Length;
- truncated input is rejected without partial state commit;
- consumed-byte reporting preserves following packets/trailing data;
- APID spans the complete 11-bit range and `0x7FF` is Idle;
- the 14-bit field is processed as Packet Sequence Count by Manager and stateful Validator, with modulo-16384 rollover; TC Packet Name interpretation and abstract Octet String service constraints are described in the [PDU profile](docs/CCSDS_133_0_B_2_PROFILE.md) (CCSDS 133.0-B-2 EC2 §§4.1.3.4.2.3, 4.1.3.4.3);
- Secondary Header Flag reflects installed secondary-header presence;
- a directional secondary header must agree with Packet Type.

## Packet error control

`PacketErrorControlMode::None` reserves no trailer. `PacketErrorControlMode::CRC16` reserves the final two Packet Data Field octets for CRC16 using configured parameters (default CRC-16/CCITT-FALSE). The trailer contributes to Packet Data Length, is encoded most-significant byte first, and is excluded from its own CRC calculation.

CRC coverage includes the primary header, optional secondary header, and application data. Bounded parsing validates the selected mode transactionally.

## PUS-C independent acknowledgement evidence

ECSS-E-ST-70-41C clause 7.4.4.1, Figure 7-9 defines the PUS-C TC secondary-header first octet as a four-bit PUS version number followed by four acknowledgement flags. Requirement 7.4.4.1.c sets the PUS version to 2. Requirement 7.4.4.1.d assigns bits 3..0 to successful acceptance, start, progress, and completion report requests respectively.

`test/src/testGroupEvidence.cpp` therefore checks a literal independent matrix for every valid four-bit acknowledgement value `0x0` through `0xF`. With fixed service type `0x11`, subtype `0x01`, and source ID `0x1234`, the expected secondary-header vectors are `20 11 01 12 34` through `2F 11 01 12 34`. Encoder output is compared byte-for-byte with each literal vector, then each literal vector is independently decoded and inspected.

The complete derivation and vector table are recorded in `docs/PUS_C_EVIDENCE.md`.

## PUS and CUC invariants

Concrete PUS types provide immutable revision/direction identity. Direction-specific tailoring controls only optional wire-layout choices. PUS-C TC source ID and TM destination ID are fixed at two octets. Spare octets are required to be zero. PUS-C TM time-reference status is a four-bit value. Numeric CUC widths and P-field state are validated before commit.

## Structured validation evidence

The Validator reports named checks for applicable generic Packet, template, sequence, secondary-header, PUS, and CUC state. Template comparison covers Packet Identification, segmentation class, packet-level PEC, and secondary-header type/tailoring. Validation does not mutate the inspected Packet or secondary header.

The release matrix in `docs/VALIDATION_EVIDENCE.md` traces every public `ValidationCode` to a direct malformed fixture, an applicable template/sequence failure, or a deliberately positive-only classification check. The evidence suite also enumerates all 26 codes, verifies stable symbolic names, and verifies that `ValidationReport::Capacity` can hold the complete public set.

In v2.1 `PusHeader` was described as a positive classification entry. The v2.2 #202 subtype hardening now explicitly rejects an adversarial header that advertises legacy PUS identity without the required typed view; see `testGroupValidator.cpp`.

## Robustness evidence

`.github/workflows/robustness.yml` adds three required automated robustness paths on supported development/release branches:

- complete native regression/conformance execution under Clang AddressSanitizer;
- complete native regression/conformance execution under Clang UndefinedBehaviorSanitizer;
- bounded libFuzzer smoke execution with ASan+UBSan across declared-size/primary-header, generic Packet, typed PUS-A/PUS-C, and CUC targets.

Each fuzz target runs with bounded generated-input count, input length, per-input timeout, and RSS. Successful bounded Packet parsing is asserted never to consume beyond supplied input and to agree with the primary-header declared packet boundary. Successful CUC decode is asserted to re-encode to the same complete encoded value.

The C++ ownership layer remains vector-backed. The C11 core exposes caller-owned buffer/view APIs with local no-allocation/zero-copy guarantees where documented. These robustness gates are not a claim that the complete library is globally allocation-free. See `docs/ROBUSTNESS.md`.

## Current evidence

The v2.1.0 release is supported by:

- hosted native regression/conformance coverage for the C11 and C++17 APIs, including capacity-boundary and diagnostic-bit-formatting regressions; final candidate counts and success are established by the required CI gates (the historical Pi 5 run at `3c93e6b` passed 134 tests);
- independent fixed generic and PUS byte vectors, including the complete 16-value PUS-C TC acknowledgement matrix;
- a documented negative matrix covering the complete 26-code structured Validator surface;
- negative tests for version, ranges, length, CRC, identifier, segmentation, sequence, PUS fields/tailoring, and CUC configuration;
- Linux and Windows CI plus Doxygen;
- CLI integration;
- installed-package consumer and standalone examples;
- Ubuntu 22.04 package/cross-build generation;
- Cortex-M compile/link coverage of Packet, PUS, raw-buffer, and Validator APIs;
- dedicated Clang ASan and UBSan native-suite jobs;
- bounded four-target libFuzzer smoke CI under ASan+UBSan for v2.1; the [v2.2 robustness guide](docs/ROBUSTNESS.md) covers the fifth receiver target.

The frozen v2.1.0 implementation `8d6fe89` **passed Raspberry Pi 5/native arm64 and physical NUCLEO-H755ZI-Q/Cortex-M7 qualification on 2026-10-25**, including 138/138 Pi native tests and all eight MCU acceptance sections. Exact source/package/ELF evidence is in `docs/V2_HARDWARE_VALIDATION.md`. Earlier PASS evidence for `3c93e6b` remains historical. The [release publication record](RELEASE_NOTES.md#release-and-publication-evidence) identifies the tagged source and published assets. The post-v2.1 `develop` tree requires independent v2.2 qualification according to the [roadmap](docs/V2_2_ROADMAP.md).

## Change control

Changes to packet wire behavior, selected normative baselines, or the conformance boundary require coordinated updates to this matrix, `COMPLIANCE.md`, the detailed PDU profile, PUS evidence, structured-validation evidence, and robustness documentation.


## v2.1 C-core change control

The C-core migration does not alter the standards baseline or claim boundary.
Optimizations must preserve independent generic/PUS wire vectors, the complete
PUS-C acknowledgement matrix, parser and tailoring negatives, and the structured
validation evidence. Round-trip tests alone are not sufficient evidence of
conformance. Broader performance characterization is tracked separately in issue
#163 and cannot be used to justify wire-semantic changes.


## v2.2 integration checkpoint (development only, 2026-12-09)

The traceability table above describes the implemented **subset** and
the published v2.1.0 evidence; it does not confer release status on the
current integration branch. All twelve D-01–D-12 duplication-maintenance
work packages are integrated at `develop`
`f8b00a7481c23bae9e8773ba70795514d2c4266a`.
The same integrated SHA passed combined Linux, Windows and robustness CI.
The [final clone scan and retained-code disposition](docs/V2_2_DUPLICATION_FINAL_AUDIT.md)
covers code structure, **not** an independent proof of CCSDS compliance;
the [matched performance campaign](docs/PERFORMANCE.md) exposes the
historical no-CRC split-parse timing cost. Follow-up #241/#243 integrated at
`3ef635213f2bd1f316297da137947b0a8d1c5d47`; combined Linux/Windows/robustness CI passed. The new
independent plain/CRC-only split vectors and segmented rollover vectors
exercise C++ ownership and failure preservation. No C11 wire rule or public
header changed. The combined performance record supersedes the earlier
timing checkpoint while preserving its historical evidence.

No additional CCSDS protocol layers or abstract services are claimed.
A v2.2 compliance decision requires final source identity, a reviewed
evidence snapshot, and native/physical target qualification. Historical
v2.1.0 real-hardware evidence is not transferred to v2.2 by inference.
