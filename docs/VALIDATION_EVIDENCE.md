# Structured validation evidence matrix

## Purpose

This matrix records how the public `ccsds::ValidationCode` surface is exercised for v2.2.0, retaining the v2.1.0 traceability. It distinguishes direct malformed fixtures, template/sequence-state failures, and presence/classification checks. A check is not required to have an artificial failing object when its semantics are intentionally positive-only.

## Matrix

| ValidationCode | Release evidence |
|---|---|
| `PrimaryHeader` | direct invalid Header state in `testGroupEvidence.cpp` |
| `PacketVersion` | direct non-zero Space Packet version in `testGroupEvidence.cpp` |
| `PacketDataLength` | incoherent encoded length in `testGroupValidator.cpp` and bounded parser negatives |
| `Crc16` | application-data corruption after finalization in `testGroupValidator.cpp`; parser CRC corruption; v2.2 custom-parameter and independent primary/secondary/application span mutation vectors (#202/#218) |
| `SecondaryHeaderPresence` | direct flag/object mismatch in `testGroupEvidence.cpp` |
| `SecondaryHeaderDirection` | primary Packet Type corrupted against concrete PUS direction in `testGroupValidator.cpp` |
| `SequenceFlags` | continuation without open sequence and unsegmented-before-close cases in `testGroupValidator.cpp` |
| `SequenceCount` | discontinuous sequence count in `testGroupValidator.cpp` |
| `PacketIdentifier` | template APID/Packet Identification mismatch in `testGroupValidator.cpp` |
| `SegmentationClass` | segmented packet against unsegmented template in `testGroupValidator.cpp` |
| `TemplatePacketErrorControl` | template/packet PEC mismatch in `testGroupValidator.cpp` |
| `TemplateSecondaryHeader` | template/PUS tailoring mismatch in `testGroupValidator.cpp` |
| `PusHeader` | positive classification; v2.2 adversarial legacy PUS classifier spoof is rejected without a concrete typed view in `testGroupValidator.cpp` (#202) |
| `PusRevision` | invalid concrete PUS revision fixture in `testGroupEvidence.cpp` |
| `PusDirection` | invalid concrete PUS direction fixture in `testGroupEvidence.cpp` |
| `PusPacketType` | invalid direction fixture in `testGroupEvidence.cpp` and primary Packet Type corruption in `testGroupValidator.cpp` |
| `PusTailoring` | invalid revision/direction fixtures and invalid PUS-A identifier-width tailoring in `testGroupEvidence.cpp` |
| `PusSecondaryHeaderSize` | invalid TC field state producing non-serializable/size-incoherent PUS header in `testGroupValidator.cpp` |
| `PusReservedBits` | malformed PUS-C first octet in `testGroupValidator.cpp`; parser reserved/version negatives |
| `PusSpareFields` | non-zero trailing spare evidence fixture in `testGroupValidator.cpp` and direct parser rejection |
| `PusAcknowledgement` | acknowledgement value wider than four bits in `testGroupValidator.cpp`; full valid `0x0..0xF` matrix in `testGroupEvidence.cpp` |
| `PusSourceId` | source identifier exceeding configured width in `testGroupValidator.cpp` |
| `PusDestinationId` | destination identifier exceeding PUS-A tailored width in `testGroupEvidence.cpp` |
| `PusPacketSubcounter` | non-zero PUS-A TM subcounter while field is disabled in `testGroupValidator.cpp` |
| `PusTimeReferenceStatus` | PUS-C TM status wider than four bits in `testGroupEvidence.cpp` |
| `PusTimestamp` | CUC timestamp exceeding configured width in `testGroupValidator.cpp` |

`testGroupEvidence.cpp` also enumerates all 26 public codes, verifies every code has a non-unknown symbolic name, and checks that `ValidationReport::Capacity` can contain the complete public set.

## Parser and Validator separation

Some malformed wire encodings are rejected before a `Packet` object can validly contain them. Those cases are covered by parser tests rather than reconstructed as impossible in-memory states solely to make Validator fail. Conversely, Validator-only template and sequence checks operate on already parsed/constructed packets and therefore do not require a malformed byte vector.

Where both layers apply, release evidence includes both direct parser rejection and the corresponding structured Validator check. The bounded fuzz/sanitizer gates add memory-safety and undefined-behavior evidence across the same parsing surfaces but do not replace the semantic fixtures in this matrix.

## v2.2 generic packet and Manager follow-up (2026-12-09)

PR #241 adds literal no-CRC and CRC-only split-input vectors, caller input
mutation/destruction and late capacity rollback in `testGroupParsing.cpp`.
PR #243 adds literal first/continuing/last segmented packets including
modulo-16384 rollover, caller input lifetime and rejection preservation in
`testGroupManagement.cpp`. Combined source `3ef635213f2bd1f316297da137947b0a8d1c5d47`
passed Linux/Windows/robustness CI, including 190/190 C++ tests on Ubuntu
24.04. Existing 26 public validation codes and their traceability remain
unchanged. This is hosted regression evidence, not physical qualification.

## v2.2.0 final target checkpoint (2026-12-12)

The replacement candidate `58826e2b8e750e238eb77dfd33536551a2d8d762` passed native Pi 5 C11 3/3, C++ 190/190, installed package isolation, CLI and shared hardware acceptance, and the eight-section physical Cortex-M7 acceptance. Integrated Linux, Windows and robustness CI passed. See the [exact-source hardware record](V2_HARDWARE_VALIDATION.md#v220-physical-qualification-record-2026-12-12) for build identities and scope. No new public validation codes or normative claims were introduced by the packaging correction. The H755 shared acceptance covers a subset of the full hosted matrix, not every code or every PUS/CUC combination.
