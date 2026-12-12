<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# Changelog

All notable changes to CCSDSPack are documented here. Upgrade-specific v1.2-to-v2
source/configuration mapping is maintained in `docs/MIGRATION_V1_TO_V2.md`.

## [2.2.0] - 2026-12-12

### Added

- Allocation-free incremental C11 sync-framed stream receiver with bounded recovery and caller-managed timeouts.
- Split-input packet views and structured parse diagnostics sharing the contiguous C11 packet policy.
- Bounded C++ CUC encode/decode, stateless validation and exact Manager count/full-width index APIs.
- Independent negative, boundary, ownership and failure-transactionality coverage; stream-receiver fuzz target.

### Changed

- Consolidated packet, PUS, CUC, validation and sequence-rule authority in C11; maintained C++ ownership interfaces.
- Reduced temporary copying in split Packet decoding and Manager segmentation; Validator CRC uses incremental spans.
- Hardened PUS TM encode/decode, raw DataField setters, Packet finalization and hosted configuration transactionality.
- Clarified owning C++ capacity limits, callback-free snapshots and legacy saturated count accessors.
- Reconciled user guides, mission configuration, release evidence and documentation navigation.
- Corrected absolute hosted install runtime paths so installed tools resolve their packaged C/C++ libraries; added runtime-isolation, relocated DEB and native C11 acceptance gates (#254/#255).

- Require fresh, complete versioned x86_64 DEB, arm64 DEB and MCU archive generation and identity checks before release publication; propagate every package build failure.

### Qualification

The [roadmap](docs/V2_2_ROADMAP.md) records hosted acceptance and remaining release gates. [Performance evidence](docs/PERFORMANCE.md) contains the repeated matched results and bounded timing tradeoffs. Both physical platforms passed on the replacement frozen candidate `58826e2b8e750e238eb77dfd33536551a2d8d762`; see the [hardware record](docs/V2_HARDWARE_VALIDATION.md). Final matched hosted performance review is accepted. Release approval was given on 12 December 2026. For actual publication status and artifact identities, see the [release record](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251) and [release catalogue](https://github.com/ExoSpaceLabs/CCSDSPack/releases).

## [2.1.0] - 2026-10-25

See [v2.1.0 release notes and publication evidence](https://github.com/ExoSpaceLabs/CCSDSPack/blob/b37cfd876aee7ae03fa488be0c786cd8d836bd3f/RELEASE_NOTES.md#release-and-publication-evidence) for the tagged assets, CI and qualified implementation identity.

### Architecture

- Added an authoritative C11 protocol core for primary-header handling, packet views,
  packet finalization/encoding, CRC16, CUC, PUS-A/PUS-C codecs, validation,
  segmentation/reassembly, and stream primitives.
- Preserved the established C++17 Packet/Manager ownership and convenience API.
- Added installed `ccsdspack::c` CMake target and a C-only build/consumer path that
  does not require a C++ compiler or runtime.
- Removed avoidable bridge copies and aggregate temporaries from key C++ parsing and
  serialization paths.

### Pre-release correctness and packaging fixes

- Prevent wrapped available-capacity reporting when packet data-field capacity is reduced below already-stored content; add Packet and Manager regression coverage (issue #172).
- Restrict host-only C++ file I/O and configuration declarations from MCU builds, and align installed headers with C-only, hosted C++ and MCU package profiles.
- Pin **only the standalone STM32H755 validation harness** to DAS v0.1.0 with tag-to-commit verification. CCSDSPack itself does not link against or require DAS.

### Performance and footprint

- Matched v2.0-main vs v2.1 Release benchmarks show owning raw parse improvements of
  1.6x to 4.8x without CRC and 1.02x to 1.19x with CRC across measured packet sizes.
- Owning raw parse allocations were reduced from 9/11 to 3 per operation.
- Public vector-returning packet serialization was reduced to one allocation in the
  measured cached/refinalized cases.
- The low-level C packet view remains allocation-free and performs no transport-adapter
  bridge copy.
- Matched Cortex-M7 retained text increased by 3,928 bytes (+10.8%) in the documented
  `--gc-sections` comparison.
- Completed matched PUS/CUC/Validator/Manager/stream characterization in issue #163,
  recording both gains and regressions; focused CUC wrapper optimization remains tracked in issue #166.

### Standards and validation

- Preserved the v2 compliance scope for CCSDS 133.0-B-2 Issue 2 + Editorial Change 2,
  ECSS-E-70-41A PUS-A, ECSS-E-ST-70-41C PUS-C, and the supported CCSDS 301.0-B-4 CUC subset.
- Preserved independent wire-vector evidence, including the complete PUS-C TC
  acknowledgement matrix `0x0..0xF`.
- Expanded the hosted native regression/conformance suite with capacity-shrink, installed-MCU API, and bounded diagnostic bit-formatting regression coverage.
- Preserved structured negative validation evidence for all 26 public validation codes.
- Kept dedicated ASan, UBSan, and bounded libFuzzer robustness gates.

### Hardware and packaging

- Added standalone DAS/OpenOCD NUCLEO-H755ZI-Q validation with no STM32CubeIDE/HAL/BSP dependency.
- Qualified the hard-float Cortex-M7 startup path and recorded physical
  `CCSDSPACK_HARDWARE_TEST:PASS`.
- Added one-command Raspberry Pi 5/native arm64 package validation and recorded
  `CCSDSPACK_AARCH64_TEST:PASS`.
- Hardened package/version/architecture identity checks and release evidence capture.

## [2.0.0] - 2026-08-31

### Highlights

- Established the v2 C++17 Packet/Manager API and standards-oriented PUS-A/PUS-C model.
- Added bounded transactional parsing, structured validation, Packet-level PEC policy,
  numeric CUC support, installed-package consumers, robustness gates, and hardware evidence.
- Published native x86_64/arm64 packages, Cortex-M MCU package, GitHub Release assets,
  and GHCR images from the approved tag.

## [1.2.0] - 2026-08-02

### Added

- CCSDS 133.0-B-2 Issue 2 plus Editorial Change 2 Space Packet PDU profile and compliance traceability.
- `PacketErrorControlMode::None`, bounded parsing with consumed-byte reporting,
  exact `getSerializedSize()`, independent golden vectors, installed-package consumer
  validation, and Raspberry Pi 5 / STM32H755 release evidence.

### Changed

- Correct Packet Data Length semantics and packet-boundary handling.
- CRC16 coverage/validation, sequence-count handling, complete Packet Identification
  binding, APID/Idle behavior, and non-mutating inspection were hardened.

## Earlier releases

Earlier release details remain available in repository history and GitHub Releases.

