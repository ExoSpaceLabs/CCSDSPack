<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDSPack v2.1 compliance statement

## Release claim

CCSDSPack v2.1.0 preserves the documented **CCSDS 133.0-B-2, Issue 2,
including Editorial Change 2, Space Packet PDU profile** together with the
supported direction-specific secondary-header layouts from
**ECSS-E-70-41A (PUS-A)** and **ECSS-E-ST-70-41C (PUS-C)** and the documented
subset of **CCSDS 301.0-B-4 basic CUC time**.

The v2.1 C11-core migration changes implementation architecture, ownership,
copying, and allocation behavior. It does **not** expand or relax the normative
claim. The C and C++ layers must produce the same standards-defined wire
encodings and preserve the same accepted/rejected semantic states.

The PUS claim remains limited to the implemented TC/TM secondary-header codecs
and documented tailoring. It is not a claim to implement complete PUS services
or a complete PUS application.

## Covered scope

The release scope includes:

- the fixed six-octet Space Packet Primary Header and exact Packet Data Length semantics;
- Packet Version Number `000`, TM/TC Packet Types, the complete 11-bit APID range,
  Idle Packet structure, Sequence Flags, and modulo-16384 Packet Sequence Count handling;
- checked construction, finalization, serialization, bounded transactional parsing,
  stream management, and application-data reassembly;
- generic packet-level `PacketErrorControlMode::{CRC16,None}`;
- PUS-A and PUS-C TC/TM secondary headers with intrinsic revision/direction identity;
- supported direction-specific PUS tailoring, reserved/spare-field validation,
  identifier-width constraints, PUS-A TM packet subcounter, and optional TM CUC timestamps;
- PUS-C two-octet TC source ID and TM destination ID;
- numeric basic CUC time with explicit epoch metadata, P-field policy,
  and coarse/fine widths;
- fixed-capacity named validation checks for packet, template, sequence,
  secondary-header, PUS, and CUC state;
- native C11 caller-buffer/view APIs and the compatible C++17 Packet/Manager ownership layer;
- hosted and `CCSDSPACK_BUILD_MCU` builds.

## Claim boundary

CCSDSPack v2.1.0 does not claim the complete abstract CCSDS Packet or Octet
String Services, a complete protocol entity, a completed PICS, complete PUS
services, transfer frames, virtual channels, CFDP, COP-1, transport bindings,
calendar-time conversion, leap-second handling, or mission time correlation.

The optional CRC-16/CCITT-FALSE trailer is a CCSDSPack packet-level convention
encoded inside the Packet Data Field; CCSDS 133.0-B-2 does not define it as a
separate top-level Space Packet field. The optional Manager synchronization
marker is external stream framing and is not part of a Space Packet.

## Conformance preservation across the C-core migration

Performance or implementation changes are accepted only when the existing
standards evidence remains green:

- independent fixed generic Space Packet vectors;
- PUS-A TC/TM fixed vectors and tailoring/negative fixtures;
- PUS-C TC/TM fixed vectors and reserved/direction/tailoring negatives;
- the complete independent PUS-C acknowledgement matrix `0x0..0xF`,
  traced to ECSS-E-ST-70-41C clause 7.4.4.1;
- structured negative validation coverage for all 26 public `ValidationCode` entries;
- bounded parser/length/CRC/version/identifier/segmentation negative tests;
- sanitizer and bounded fuzz robustness gates.

Round-trip behavior alone is not treated as sufficient conformance evidence.

## v2.1 release evidence

The frozen current v2.1.0 implementation `8d6fe89` passed hosted CI, native
Raspberry Pi 5 arm64 (2026-10-25) and physical STM32H755 Cortex-M7 validation
(2026-10-25). The earlier `3c93e6b` implementation and its October 11 target
PASS evidence remain historical. Promotion PR #178 is merged into `main` and
GitHub resolves tag `v2.1.0`; release asset/GHCR publication was not
independently checked in the 2026-11-13 v2.2 architecture audit.

The recorded evidence includes:

- **138/138 native Raspberry Pi 5 regression/conformance tests** on the frozen implementation (historical October 11 candidate: 134/134);
- Linux and Windows hosted CI, Doxygen, CLI integration, installed-package
  consumers/examples, and native/cross-package generation;
- dedicated Clang ASan and UBSan execution plus bounded libFuzzer smoke tests;
- a true C-only build/consumer path with no C++ compiler/runtime dependency;
- matched v2.0-vs-v2.1 performance/allocation evidence for owning raw parsing
  and packet serialization;
- Raspberry Pi 5 native arm64 installed-package execution with
  `CCSDSPACK_HARDWARE_TEST:PASS` and `CCSDSPACK_AARCH64_TEST:PASS`;
- physical NUCLEO-H755ZI-Q / Cortex-M7 execution with
  `CCSDSPACK_HARDWARE_TEST:PASS` using the standalone DAS/OpenOCD harness.

Broader matched PUS/CUC/Validator/Manager/stream performance characterization
was completed in issue #163. The measured CUC wrapper regression remains tracked
in historical issue #166, now closed for the approved bounded/owning dual-API design. Neither performance work item
changes the CCSDS/ECSS conformance boundary.

The current **v2.2 development tree** is not covered by the frozen v2.1
physical results. Its [deep architecture audit](docs/V2_2_ARCHITECTURE_AUDIT.md)
records the historical issues and subsequent integrated dispositions. Physical v2.2 qualification must use a new frozen source/build/harness identity. The current development review is not a new release claim.

Detailed scope and traceability are maintained in:

- [CCSDS Space Packet compliance matrix](CCSDS_COMPLIANCE.md);
- [Space Packet PDU profile](docs/CCSDS_133_0_B_2_PROFILE.md);
- [PUS/CUC compliance baseline](docs/PUS_CUC_COMPLIANCE.md);
- [PUS tailoring](docs/MISSION_TAILORING.md);
- [PUS-C independent evidence](docs/PUS_C_EVIDENCE.md);
- [Structured validation](docs/VALIDATION.md);
- [Structured validation evidence](docs/VALIDATION_EVIDENCE.md);
- [Robustness validation](docs/ROBUSTNESS.md);
- [Performance evidence](docs/PERFORMANCE.md);
- [v2 hardware validation](docs/V2_HARDWARE_VALIDATION.md);
- [v2.1 release acceptance list](V2_TRANSITION_ACCEPTANCE_LIST.md).


## v2.2 development evidence (not a release claim; 2026-12-09)

The released v2.1.0 compliance boundary above is **unchanged**.
The v2.2 `develop` source at
`f8b00a7481c23bae9e8773ba70795514d2c4266a`
completed production duplicate-code work D-01–D-12 in issue #222.
Combined Linux, Windows and robustness CI passed on that exact source;
a duplicate-code scan and five-pair **hosted** 21-scenario comparison with
v2.1.0 have also been recorded. Those tests are implementation-regression
evidence, **not** a new standards-conformance claim or real-target
qualification. Subsequent #241/#243 are integrated at `3ef635213f2bd1f316297da137947b0a8d1c5d47`;
combined Linux/Windows/robustness CI passed (190/190 C++ tests on Ubuntu
24.04). Both remove temporary owning C++ copies without changing C11 wire
policy, public headers or supported profiles. The combined benchmark recovers
the targeted split-decode regression; three repeat campaigns recover
segmentation at campaign-median level and explicitly disposition residual
hosted timing in [performance evidence](docs/PERFORMANCE.md).
No release acceptance or target timing guarantee is inferred.

The library continues to claim only the documented Space Packet PDU,
PUS-A/C TC/TM secondary-header and basic numeric CUC **subsets**.
Generic packet-level CRC selection does not imply that every supported
codec configuration is an unmodified conforming ECSS telecommand,
and timestamp-disabled ordinary PUS-C TM requires mission-profile
justification. See [PUS/CUC claim boundary](docs/PUS_CUC_COMPLIANCE.md)
and [scoped final duplication audit](docs/V2_2_DUPLICATION_FINAL_AUDIT.md).
The final v2.2 release source has not been frozen; no new native
Raspberry Pi 5 or physical STM32H755 result is claimed.
