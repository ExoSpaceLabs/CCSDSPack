<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDSPack compliance statement

## Baseline and scope

The v2.2.0 implementation provides the following documented profiles, retaining the normative scope of v2.1.0. Qualification status is tracked in the [roadmap](docs/V2_2_ROADMAP.md).

| Standard | Supported scope | Requirement and evidence reference |
| --- | --- | --- |
| CCSDS 133.0-B-2, Issue 2, EC2 (September 2024) | Space Packet PDU, sequence control and packet processing | [CCSDS traceability](CCSDS_COMPLIANCE.md) · [PDU profile](docs/CCSDS_133_0_B_2_PROFILE.md) |
| ECSS-E-70-41A (30 January 2003) | Supported PUS-A TC/TM secondary-header layouts | [PUS/CUC compliance](docs/PUS_CUC_COMPLIANCE.md) |
| ECSS-E-ST-70-41C (15 April 2016) | Supported PUS-C TC/TM secondary-header layouts | [PUS/CUC compliance](docs/PUS_CUC_COMPLIANCE.md) |
| CCSDS 301.0-B-4 EC1 | Basic numeric CUC | [CUC subset](docs/PUS_CUC_COMPLIANCE.md#numeric-cuc-subset) |

The allocation-free C11 core defines wire behavior; the optional C++17 layer adapts it to owning objects. The [PDU profile](docs/CCSDS_133_0_B_2_PROFILE.md) defines capacity limits and packet-level PEC. Mission-selected PUS layouts, checksum and time tagging determine applicable ECSS conformance.

## Claim boundary

The implemented profiles exclude complete abstract Packet/Octet String Services, a complete protocol entity or PICS, PUS-B and complete PUS services, transfer frames, virtual channels, routing, COP-1, CFDP, transport bindings, calendar/UTC conversion, leap-second handling and mission time correlation. See the detailed compliance guides for supported and unsupported field/layout requirements.

## Evidence and change control

Independent fixed vectors, negative fixtures and named validation checks establish the supported behavior. Round trips complement, rather than replace, independent wire evidence. [PUS-C independent evidence](docs/PUS_C_EVIDENCE.md) and [validation evidence](docs/VALIDATION_EVIDENCE.md) provide the focused matrices.

The v2.1.0 [release record](https://github.com/ExoSpaceLabs/CCSDSPack/blob/b37cfd876aee7ae03fa488be0c786cd8d836bd3f/RELEASE_NOTES.md#release-and-publication-evidence) identifies the qualified implementation, approved promotion, CI and published artifacts. The v2.2.0 replacement candidate `58826e2b8e750e238eb77dfd33536551a2d8d762` passed hosted CI and the [physical Raspberry Pi 5 and H755 campaigns](docs/V2_HARDWARE_VALIDATION.md). These exercise the documented subset, not complete protocol or PUS service conformance. Final matched performance disposition is accepted within the existing scope; evidence review and release promotion are tracked in the [roadmap](docs/V2_2_ROADMAP.md); [robustness](docs/ROBUSTNESS.md), [performance](docs/PERFORMANCE.md) and [qualification archives](docs/archive/README.md) maintain the corresponding evidence. Historical target results apply to their recorded source and build identities.

Changes to wire semantics or claim boundaries require the corresponding normative references, independent evidence and qualification updates under the [contribution workflow](CONTRIBUTING.md).
