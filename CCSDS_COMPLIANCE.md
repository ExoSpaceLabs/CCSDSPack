<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDS Space Packet compliance matrix

CCSDS 133.0-B-2 Issue 2 (June 2020), including Editorial Change 2 (September 2024), defines the normative Space Packet PDU baseline. The [compliance statement](COMPLIANCE.md) defines the release claim; the [PDU profile](docs/CCSDS_133_0_B_2_PROFILE.md) specifies the implemented field and capacity contracts.

The matrix describes the v2.2 development implementation against the same normative baseline as v2.1.0. Evidence added in v2.2 is identified as such. The replacement v2.2.0 candidate `58826e2b8e750e238eb77dfd33536551a2d8d762` passed [both physical target campaigns](docs/V2_HARDWARE_VALIDATION.md); the supported claim boundary is unchanged. Earlier physical results apply to their own recorded source.

## Traceability status

| Area | Classification | Status | Evidence |
|---|---|---|---|
| Six-octet primary header | Direct | Implemented | primary-header field/range tests, independent vectors, declared-size fuzz target |
| Packet Version Number `000` | Direct | Implemented | construction/configuration/parser negatives and structured `PacketVersion` fixture |
| TM/TC Packet Type | Direct | Implemented | primary-header tests and directional secondary-header consistency fixtures |
| 11-bit APID / Idle APID | Direct | Implemented | APID range, Idle positive/negative tests |
| Sequence Flags / 14-bit count | Direct | Sequence-count policy | Segmentation, continuity, rollover tests; TC Packet Name semantics in PDU profile (4.1.3.4.3) |
| Packet Data Length | Direct | Implemented | independent vectors, min/max/overflow/bounded-parse tests, Packet fuzz target |
| Optional secondary header | Direct/mission-tailored | Implemented | opaque/custom/PUS header tests and explicit flag/object mismatch fixture |
| User data field | Direct | Implemented | application-data and bounded-parser tests |
| Packet assembly | Implemented subset | Implemented | Packet/Manager generation and segmentation tests |
| Packet extraction | Implemented subset | Implemented | transactional bounded parser, Manager load tests, raw Packet fuzz target |
| Lower-layer transfer/reception and abstract services | Outside library | Unsupported | Scope boundary in compliance statement |
| Maximum packet size | Direct / C++ subset | Full C11 wire range; bounded C++ capacity | 65,542-octet C11 boundary and v2.2 C++ last-valid/first-invalid tests (#208); see PDU profile |
| PUS-A TC/TM headers | Supported ECSS subset | Implemented | fixed vectors, round trips, tailoring/negative tests, typed PUS fuzz path |
| PUS-C TC/TM headers | Supported ECSS subset | Implemented | fixed vectors, full `0x0..0xF` TC acknowledgement matrix, round trips, reserved/direction/tailoring negatives, typed PUS fuzz path |
| Basic numeric CUC | Supported CCSDS subset | Implemented | explicit/implicit P-field vectors, width/overflow negatives, CUC fuzz target |
| Structured validation | Library invariant | Implemented | all 26 public `ValidationCode` values traced in `docs/VALIDATION_EVIDENCE.md` |
| Memory/UB robustness | Release hardening | Implemented | dedicated Clang ASan and UBSan regression jobs plus bounded libFuzzer smoke CI |

## Related requirement evidence

- [PUS/CUC compliance](docs/PUS_CUC_COMPLIANCE.md): direction-specific ECSS layouts and numeric CUC.
- [PUS-C independent vectors](docs/PUS_C_EVIDENCE.md): ECSS-E-ST-70-41C §7.4.4.1 acknowledgement flags.
- [Validation-code traceability](docs/VALIDATION_EVIDENCE.md): all 26 public checks, including v2.2 subtype and CRC evidence.
- [Robustness gates](docs/ROBUSTNESS.md): automated sanitizer and bounded fuzz coverage.
- [Qualification archive](docs/archive/README.md): exact-source historical evidence and previous matrix snapshot.

## Change control

Maintain the matrix, profile and affected independent vectors together. Release and target acceptance follow [CONTRIBUTING.md](CONTRIBUTING.md) and the [roadmap](docs/V2_2_ROADMAP.md).
