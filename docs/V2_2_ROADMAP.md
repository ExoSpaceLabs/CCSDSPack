# v2.2 development plan

[Documentation index](README.md) | [Architecture](ARCHITECTURE.md) | [Deep v2.2 audit](V2_2_ARCHITECTURE_AUDIT.md) | [C11 API](C_API.md) | [v2.1 hardware evidence](V2_HARDWARE_VALIDATION.md)

**Status:** development on `develop`; **v2.1.0 remains the current tagged,
physically qualified release on `main`**. Neither the 2.1.0 tag nor its
published packages should be rewritten to incorporate the features below.
`VERSION` is updated as part of a dedicated v2.2 release candidate, not by
ad-hoc code commits that could trigger premature automatic tagging.

## Latest integrated v2.2 qualification checkpoint (2026-12-09)

All A-01–A-13 architecture findings were dispositioned under closed #187.
All D-01–D-12 maintenance packages in [#222](https://github.com/ExoSpaceLabs/CCSDSPack/issues/222)
are integrated. Documentation #239, split decode #241 and Manager
segmentation #243 are merged to `develop`. Combined implementation:
`3ef635213f2bd1f316297da137947b0a8d1c5d47`.

Combined [Linux](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48263833188),
[Windows](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48263833118) and
[robustness](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48263832957)
CI passed; Ubuntu 24.04 C++ tests: 190/190. All four focused PR CI groups
(including Doxygen) passed. The [follow-up clone audit](V2_2_DUPLICATION_FINAL_AUDIT.md)
retains the established single C11 wire-policy authority.

The [combined matched campaign](PERFORMANCE.md) passed 21 C++ and 14
direct-C benchmark checks. No measured C++ allocation regression;
CRC-disabled split decoding improved versus v2.1.0 at 64/1024 B
(−7.19%/−17.11%). Manager segmentation allocations fell 148→130 and
bytes 22,792→18,696, but integrated latency is +4.23% versus release.
Unchecked direct C reassembly measured +8.49%/+8.14% (about 1.3 ns);
checked reassembly improved approximately 9.6%. These timings require
explicit disposition under #242 and #222 rather than a blanket timing pass.

**Priority decision (2026-12-09):** finish integration, hosted CI and
documentation/evidence reconciliation first; resolve residual timing
acceptance, then separately authorize exact implementation freeze.
Native Raspberry Pi 5 and physical STM32H755 validation are last in the
qualification sequence, before release promotion. Hosted CI and firmware
cross-builds are not physical execution. No version, main, tag, publication
or release freeze is authorized by this checkpoint.

## Architectural rule

The C11 core owns protocol wire behavior and bounded, caller-buffer operations.
The optional C++17 layer owns containers, object lifetimes, registration of
secondary-header types, typed convenience APIs, hosted config and CLI. Moving
object ownership to C would add duplication without improving correctness.
Consolidate any remaining duplicated protocol *decisions* instead.

## Development work

| Priority | Item | Status / scope |
|---|---|---|
| P0 | [#38: incremental sync-framed C receiver](https://github.com/ExoSpaceLabs/CCSDSPack/issues/38) | **Merged** via PR #181 (commit `04fabc8c`), C11, no allocation; Linux/Windows/ASan/UBSan/fuzz/Doxygen plus C-only installed consumer PASS. |
| P1 | [#182: eliminate duplicated split-buffer packet validation](https://github.com/ExoSpaceLabs/CCSDSPack/issues/182) | **Merged into `develop` via PR #184** (`844b2fa`), issue closed. Unified C11 contiguous/split policy, retained C++ diagnostics; split CRC allocations reduced 7→5. No-CRC path ~9–10% slower in matched hosted run. See [PERFORMANCE.md](PERFORMANCE.md); physical real-target acceptance remains a future release gate. |
| P1 | [#166: optimize CUC C++ wrapper](https://github.com/ExoSpaceLabs/CCSDSPack/issues/166) | **Merged to `develop` via PR #202** (focused PR #201, issue #166 closed): optional C++17 bounded, caller-owned CUC encode/borrowed decode with the same C11 codec, existing owning API retained, and PUS-A/C TM `setTimestamp()` successful validation without temporary vector. Same-process Ubuntu 26.04: bounded encode 13.339 ns/0 alloc vs owning encode 28.980 ns/1 alloc; PUS-A/C setter ~15.25 ns/0 alloc. Legacy owning encode is unchanged; no packet-wide speedup claim. Negative vectors, 64-layout parity and transactionality tests added. CI and measured, scoped performance were accepted on `develop` SHA `aefadba71fd682545fbf5403f75d1cf6ad5fafe9`; the owning-vector API retains its old cost. See [PERFORMANCE.md](PERFORMANCE.md). |
| P1 | [#187: C11/C++ protocol validation ownership](https://github.com/ExoSpaceLabs/CCSDSPack/issues/187) | **Six source-level P1 defects merged to `develop` via PR #202**: C11 PUS TM failure-transactionality (#193/A-01); DataField null/overflow guards (#194/A-02); per-Packet CRC16 Validator (#195/A-11); read-only Manager validation (#196/A-03); RTTI-free PUS subtype safety (#197/A-04); and Packet mutable-alias/finalization coherence (#199/A-13). The six-fix combination was hosted-qualified separately in draft PR #200; final PR-head and post-merge Linux/Windows/robustness CI PASS, with 166/166 C++ unit tests on Ubuntu 24.04. Subsequent #208/#216/#218/#219 integrated the remaining implementation dispositions; #187 is closed after the final scoped architecture review and evidence reconciliation via #221. See [deep architecture audit](V2_2_ARCHITECTURE_AUDIT.md). |
| P2 | Optional C11 packet-processing context | **Defer** until EXN OBC consumers show a real need beyond existing C packet view, sequence validation, PUS codecs and reassembly; no second owning Manager. |
| Maintenance | [#176: retire obsolete v1 test configuration](https://github.com/ExoSpaceLabs/CCSDSPack/issues/176) | **Merged via PR #185** (`b0a55f0`), issue closed. Retired unused PVN=1 config and installed tester fixtures now explicit. All native/CLI/package/hosted gates passed. |
| Future | CFDP #39–#41, Python #37 | **Outside the v2.2 core migration** unless separately scoped and justified. |

## Architecture disposition decisions (2026-12-02)

These v2.2 scope/compatibility decisions were implemented through
[PR #208](https://github.com/ExoSpaceLabs/CCSDSPack/pull/208),
**squash-merged to `develop` at
`acfece808be7a82bc351904e1f435ba8fad5fb3b`**. The pre-merge
integration head `b24d35e75c65619ed60b5349f4b625f323ace134`
passed Linux, Windows, ASan/UBSan/fuzz and Doxygen, including 169/169
C++ tests on Ubuntu 24.04 and H755 firmware cross-build. Post-merge
`develop` push CI is a separate acceptance check. No real-target
qualification or release is claimed. The decisions follow
the original transition acceptance priorities: normative wire correctness,
bounded operation, independent vectors, and API continuity. Current C11
protocol authority supersedes the historical v2.0 roadmap's C++-only
implementation plan.

| Audit item | Decision and implementation gate |
| --- | --- |
| **A-05, duplicated C++ wire checks** | C11 remains the only wire source of truth. C++ object-state checks and historical diagnostic translation are legitimate, but wire range constants, identifier packing, and PUS fixed-width policy should delegate to existing C11 validators/codecs when refactored. Avoid an additional heap-allocating validation encode. **Merged via PR #216** at `b29e4fc8f3bb3f980d8547ca410e439dae3849ba` after combined CI, five matched benchmark runs and protected API compatibility acceptance. Post-merge implementation CI passed. Built-in wire scope unchanged; protected helper invalid-input tightening is documented in [boundary audit](C_CPP_BOUNDARY.md). |
| **A-06, C11 TM encode failure** | **Require failure-atomic caller output and byte count.** Focused [PR #204](https://github.com/ExoSpaceLabs/CCSDSPack/pull/204) stages at-most-eight numeric CUC octets on the stack, preflights them before caller writes and adds A/C sentinel tests. |
| **A-07, remaining performance overhead** | **Integrated:** #202 bounded CUC; #218 Validator CRC spans, five paired runs (6→2 allocations/op, 800→10 B/op, −2.234% median time); #219 private validated PUS sizing (30/30 direct comparisons improved, median reductions 20.16–49.98%). Public checked APIs and nested CUC validation retained. See [PERFORMANCE.md](PERFORMANCE.md). |
| **A-08, large Manager collections** | Keep the `uint16_t` legacy accessor with saturation, expose exact `size_t` count and full-width index methods without ambiguous overloads. [PR #205](https://github.com/ExoSpaceLabs/CCSDSPack/pull/205) implements it with boundary tests. |
| **A-09, stale v2.1 status text** | Existing release/changelog/compliance documents already distinguish the verified merged PR #178 and `v2.1.0` tag from unverified artifact/GHCR publication. Retain dated frozen hardware records; re-audit release-asset identities at release time rather than rewriting history. |
| **A-10, hosted configuration mutation** | Make `Packet::loadFromConfig*` transactional, stage a copy and commit only on success. [PR #206](https://github.com/ExoSpaceLabs/CCSDSPack/pull/206) covers late error and valid commit with public APIs unchanged. |
| **A-12, C++ versus C11 capacity** | Preserve the C++ `uint16_t` content-capacity subset in v2.2: 65,535 secondary/application octets without CRC, 65,534 with CRC16. The authoritative C11 codec retains the full CCSDS 65,536-octet wire data-field limit. [PR #207](https://github.com/ExoSpaceLabs/CCSDSPack/pull/207) adds negative/maximum tests and documentation; a wider owning C++ API is an explicit future compatibility review, not an implicit version bump. |

**Integration acceptance:** Focused PRs #204–#207 were reconciled
and merged via PR #208; the exact integration PR head passed Linux/Windows,
C-only consumers, ASan/UBSan/fuzz, Doxygen, 169/169 C++ tests on Ubuntu
24.04 and H755 firmware cross-build. Post-merge `develop` CI is recorded
separately. All
tracked architecture findings were resolved or deliberately classified in
closed [#187](https://github.com/ExoSpaceLabs/CCSDSPack/issues/187).
Native Raspberry Pi 5 and physical H755 acceptance require the eventual
frozen release candidate's exact source/build hashes. Do not promote
`main`, change `VERSION`, or tag from these candidate branches.

## Stream recovery contract

The new `ccsds_stream_receiver_t` is the **sync-prefixed, incremental**
counterpart of `ccsds_packet_stream_t` (contiguous-buffer cursor).
A sync-like sequence within a valid packet payload must never preempt the
packet. Oversized headers, invalid packets and CRC failures are rejected with
bounded suffix rescanning. A *plausibly long but incomplete* packet requires
an external timeout and an explicit resync call; the library does not own
the MCU timer, RTOS thread, DMA or transport queue. See
[STREAM_RECEIVER.md](STREAM_RECEIVER.md) for contract and sample code.

## Qualification before v2.2 publication

1. **Completed:** [PR #202](https://github.com/ExoSpaceLabs/CCSDSPack/pull/202) integrated all seven focused P1/CUC changes into `develop` at `aefadba71fd682545fbf5403f75d1cf6ad5fafe9`. PR-head and post-merge Linux/Windows/robustness CI passed. **Completed:** PR #208 integrated A-06/A-08/A-10/A-12; historical A-09 status was reconciled (publication identity remains to verify). **Completed:** PR #216 integrated A-05 after combined CI and five-run performance review. **Completed:** #218 and #219 integrated A-07 after measured acceptance. **Completed:** post-merge CI and scoped architecture/compliance reconciliation under closed [#187](https://github.com/ExoSpaceLabs/CCSDSPack/issues/187). **Completed:** #241 and #243 combined source integration, hosted CI and pre-freeze performance measurements. **Next:** finalize [#240](https://github.com/ExoSpaceLabs/CCSDSPack/issues/240), residual segmentation timing [#242](https://github.com/ExoSpaceLabs/CCSDSPack/issues/242), and [#222](https://github.com/ExoSpaceLabs/CCSDSPack/issues/222) evidence/disposition; then separately approve release freeze and complete exact-source release evidence before native/physical qualification. CUC issue #166 is closed for the approved dual-API design. Freeze only the **exact qualified source SHA** after these gates.
2. Pass Linux, Windows, Doxygen, C-only installed-package/consumer,
   ASan/UBSan, bounded fuzz and cross-package builds on that SHA.
3. Requalify a **native Raspberry Pi 5 arm64 package** and physically run
   **NUCLEO-H755ZI-Q Cortex-M7** acceptance against the same implementation;
   capture source/DEB/MCU library/ELF hashes, UART transcript and OpenOCD verification.
   Use a released DAS tag only in the STM32 hardware validation harness, not
   as a CCSDSPack library dependency.
4. Review any changes against the frozen implementation; accept only
   evidence-only documentation commits after the hardware run.
5. Promote via reviewed `develop -> main` PR, verify final `main` CI,
   automatically tag the explicit `VERSION=2.2.0` candidate, and verify
   GitHub Release assets and GHCR publication. Do not tag from feature branches.

These are **future release gates**, not claims of physical validation for
post-2.1 features.

## C11/C++17 validation ownership

The library-wide [boundary audit](C_CPP_BOUNDARY.md) defines **C11 as the sole
protocol-rule authority** and C++ as the owning object/adaptation layer.
PRs #188, #189 and #190 are merged into `develop`: duplicate CUC/PUS TM encode
and PUS TM decode preflights have been removed, and primary-header setters
now use the C11 field-reason validator. Historical C++ error diagnostics and
transactional failure handling have regression coverage. PR #202 subsequently integrated the six P1 source-level fixes and the
bounded CUC/PUS TM timestamp optimization; the exact merged source passed
hosted CI with 166/166 C++ tests. The [2026-11-13 deep
audit](V2_2_ARCHITECTURE_AUDIT.md) preserves the original findings and
now records the integrated dispositions through #219. The final scoped architecture evidence reconciliation and combined develop CI were accepted under closed #187. Release gates remain separate.
CUC #166 is closed for the approved dual-API performance decision.
Passing hosted CI and MCU cross-builds does **not** constitute physical
v2.2 qualification.
