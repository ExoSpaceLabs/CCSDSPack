# v2.2 integrated duplication cleanup: residual audit and disposition

**Review date:** 2026-12-09  
**Source:** `develop` commit `f8b00a7481c23bae9e8773ba70795514d2c4266a` (D-01 through D-12 integrated).  
**Tracking:** [issue #222](https://github.com/ExoSpaceLabs/CCSDSPack/issues/222).  
**Scope:** source-level similarity classification and the original D-item acceptance contracts, **not** a new normative certification, semantic proof, release freeze, or real-target test.

## Integrated source and CI

D-11's final hosted-only benchmark utilities were merged via
[PR #238](https://github.com/ExoSpaceLabs/CCSDSPack/pull/238)
at `f8b00a7481c23bae9e8773ba70795514d2c4266a`.
The exact candidate head `3711703ab667675cc799a952dfd8f4f4a3cf808c`
passed Linux, Windows, robustness (ASan/UBSan/fuzz) and Doxygen.
Its Linux job exercised the PUS, packet-preflight and reassembly direct-C
source bundles while pinning both benchmark source and measurement-header
hashes. It did **not** change production source or the historical full
protocol benchmark.

Post-merge `develop` CI passed [Linux 48213747107](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48213747107),
[Windows 48213747014](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48213747014),
and [Robustness 48213747104](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48213747104).
Hosted and cross-build evidence is not native Pi 5 or physical STM32H755 validation.

## Identical-harness scan

The original scanner `test/audit/duplicate_code_audit.py`, held on
`test/v2.2-duplicate-code-audit`, was run against the exact integrated
source above in [run 48213801832](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48213801832).
It uses 50 exact tokens, 75 normalized tokens, and 8 repeated support lines
as minimum thresholds. The run uploaded the complete clone-inventory JSON.

| Metric | Initial audited source `3fa6776f` | Integrated D-11 `f8b00a74` |
| --- | ---: | ---: |
| Tracked files | 221 | 232 |
| Scanned source/support files | 156 | 167 |
| C/C++ files | 103 | 114 |
| C/C++ tokens | 132,781 | 137,631 |
| Exact-token candidates | 81 | 63 |
| Normalized noncontained candidates | 418 | 396 |
| Exact support-line candidates | 11 | 11 |

An individual logical clone may generate many overlapping candidate records,
especially after identifier/literal normalization. These numbers **are not**
defect counts or a directly normalized measure of production duplication.
No identical whole source files were found; whole-file identity was confined
to small `.gitignore` groups.

The **complete JSON artifact**, not only the first 25 printed log entries,
was inspected. It contains **23 production-to-production exact-token records
across 11 distinct file pairs**, and **128 production-to-production normalized
records across 21 distinct file pairs** (counting a file matched with itself
as one pair). The largest normalized overcount comes from the independently
named error/validation enums and C/C++ error-name mapping. The complete
inventory remains attached to audit run 48213801832; no production pair is
excluded from the group-level dispositions below.

## Residual production findings

The following classifications refer to the **actual source on the scanned
commit**. They do not authorize a blanket elimination of superficially
similar code.

| Scanned region | Review and disposition | Outcome |
| --- | --- | --- |
| `src/exec_encoder.cpp:49–94` vs `src/exec_decoder.cpp:56–102` | Both hosted tools declare options and validate the mandatory input/output/config paths in the same externally observable order. D-08 already centralizes `parseArguments`, `requireCliPath`, `checkCliFile`, framing and template preparation in `exec_utils`. The decoder additionally owns trailing-output, mandatory `validation_enable`, stream framing and disabled-on-load validation; encoder owns unsegmented-capacity and conditional framing behavior. Further unification would require extra callbacks/mode switches solely to preserve help messages, error order and exit codes. | **Retain the small CLI-specific orchestration**, sharing the underlying primitives. No confirmed second wire implementation. |
| `src/c/pus_tc.c` and `src/c/pus_tm.c` repeated A/C encode/decode scaffolding | Revision- and direction-specific field order, identifier widths, required checks and error precedence must remain independently legible. Both already use C11 shared primitives for byte access, spare writing, field checks and checked/private sizes. TM late-CUC-failure output is staged and transactional. Generic templating or merged codecs would increase wire-mismatch risk for little demonstrated benefit. | **Retain normative per-layout codecs**, not a second authority in C++. |
| `inc/PusSecondaryHeaders.h`, `inc/CCSDSPacket.h`, `inc/CCSDSBuffer.h` | Similar declarations express four concrete TC/TM identities and distinct overload signatures/ownership contracts. Folding these into an opaque shared API would break source compatibility or weaken typed interfaces. | **Retain public API repetitions**. |
| `src/c/error.c` versus `src/c/validation.c` | The scanner normalizes unlike symbolic names. These switches map different public enums to different distinct strings (`ccsds_status_t` error names versus `ccsds_validation_code_t` check descriptions). They are not duplicate wire or policy decisions. | **Normalized-token false positive**; retain independent mappings. |
| `src/CCSDSValidator.cpp`, `src/CCSDSPacket.cpp`, `src/PusSecondaryHeaders.cpp`, `src/CCSDSTime.cpp` | Remaining short matches are report/check-specific paths, overload-specific parsing or conversion/commit sites. D-01/D-02/D-03/D-04/D-06/D-07/D-10/D-12 removed confirmed common implementation, preserving independent failure precedence, staging and C11 rule authority. Do not equate repeated ownership checks with duplicated protocol law. | **Retain guarded object-layer boundaries**; no new independently verified defect from this threshold-based scan. |
| `inc/CCSDSResult.h`, `inc/ccsdspack/c/error.h`, `inc/ccsdspack/c/validation.h` | `ErrorCode` and C11 `ccsds_status_t` intentionally preserve corresponding legacy numeric codes; the C++ `errorCodeName` distinguishes `NONE` from C11 `OK` and is a public inline compatibility helper. The separate validation-code list has **26 different semantic entries**, not redundant error values. Replacing the independently named enums with a shared macro or forwarding C++ diagnostics to C statuses risks ABI/source and text compatibility. | **Retain distinct public contracts**; normalized C/C++ name/code overlaps are not duplicated wire policy. |
| `src/CCSDSHeader.cpp`, `src/CCSDSDataField.cpp`, `inc/CCSDSManager.h` | Header setters repeat object construction but delegate checked decisions to `Header::setData` and C11 primary-header validation. DataField's byte-backed/custom/factory secondary-header paths share bounds helpers while preserving distinct object registration and error precedence. Manager raw overloads are intentional owning vector adapters, not a second wire codec. | **Retain public setter/adapter structure**; no new protocol-authority duplication. |
| `src/exec_validator.cpp` relative to encoder/decoder | The validator has a different accepted option set, required-field set, help/diagnostic flow and packet semantics. All three tools already call the common hosted argument/template/framing utilities. | **Retain tool-specific dispatch**, share low-level helpers. |
| `inc/ccsdspack/c/pus_tc.h` versus `inc/ccsdspack/c/pus_tm.h` | Similar declarations intentionally expose different TC and TM structure layouts, revision-specific tailoring types and independent documented failure-transactionality contracts. | **Retain protocol-specific C11 public declarations**. |
| Production-to-test matching | Fixed-vector oracles, negative tests, package/hardware consumers and implementation exercise the same API deliberately. Deleting independent oracle code would decrease evidentiary independence. | **Retain independent conformance consumers**. |

## Other residuals and limitations

- `test/performance/protocol_benchmark.cpp` duplicates some auxiliary
  allocation/timing code found in `test/performance/benchmark_measurement.h`.
  It is intentionally **byte-identical to the historical matched benchmark**
  (SHA-256 `b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`).
  D-11 consolidated the auxiliary C++ and direct C test infrastructure instead
  of changing the historical experiment retroactively.
- Repetition between `test/c`, `test/src`, `test/fuzz`,
  `test/package_tester` and examples preserves independent test oracles,
  revisions, failure fixtures, and independently installable demonstrations.
- Eleven support-line hits reflect similar example configuration fields and
  CI workflow boilerplate. The three groups of identical `.gitignore`
  files contain no protocol logic.
- The scanner is a heuristic: its thresholds can miss shorter duplication,
  and normalized candidates are not all reviewed line-by-line.
  This **focused classification is not an exhaustive semantic audit**.
  Any subsequently reproducible wire-rule duplicate or safety regression
  requires a new focused issue and negative regression test, not a bulk
  refactor to chase clone-count reductions.

## Historical D-series gate disposition (before #241/#243)

**D-01 through D-12 are source-integrated.** The repeat clone inventory,
reviewed residual categories and combined hosted CI establish a
**scoped duplication-cleanup disposition**. No public API/ABI change,
additional wire format, or new mandatory heap ownership is authorized here.

The [pre-freeze release-wide matched campaign](PERFORMANCE.md) is a
**separate gate**. It finds measurable CRC-disabled split parse slowdown and
hosted measurement variability, requiring explicit release-performance
acceptance/exception before #222 closure. No final release-source freeze or
native Raspberry Pi 5/physical STM32H755 qualification has occurred.
`VERSION` stays `2.1.0`; `main` and tag `v2.1.0` remain untouched.


## Combined optimization follow-up (2026-12-09)

[#241](https://github.com/ExoSpaceLabs/CCSDSPack/pull/241) and
[#243](https://github.com/ExoSpaceLabs/CCSDSPack/pull/243) are merged. The
identical scanner was rerun on integrated `3ef635213f2bd1f316297da137947b0a8d1c5d47`
in [run 48263891264](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48263891264)
(job 148164293820, complete inventory artifact 16264612093).

| Metric | D-11 checkpoint | Combined implementation |
| --- | ---: | ---: |
| Tracked files | 232 | 233 |
| Scanned source/support files | 167 | 167 |
| C/C++ files | 114 | 114 |
| C/C++ tokens | 137,631 | 138,392 |
| Exact-token candidates | 63 | 64 |
| Normalized noncontained candidates | 396 | 396 |
| Exact support-line candidates | 11 | 11 |

The diff from the previously audited source modifies only two production
translation units (`CCSDSPacket.cpp`, `CCSDSManager.cpp`), two test
translation units and documentation. No C11 implementation or public
header changes. The repeat scan still finds no identical whole source
files. The newly printed 71-token same-file Packet match (lines
736–747 vs 861–870) is the plain contiguous/split facade orchestration:
secondary-header presence rejection, owning DataField staging and final
commit. The actual byte validation, adaptation, payload setter and
commit operations are already shared. The bounded contiguous entrypoint
returns consumed bytes and supports installed prototypes; the split
entrypoint demands exact body length and returns ResultBool. Retain the
small object-boundary orchestration for now; no second wire-rule authority
or redundant owning payload vector is introduced. Manager now passes a
C11-planned span directly to its existing owning setter. New fixed vectors
and negative/ownership tests remain independent.

This follow-up reviews the scan summary, printed production matches and
the changed production paths, not a new exhaustive line-by-line audit
of all normalized candidates. The prior full-inventory dispositions
remain relevant to unchanged regions; the new complete inventory is
retained as an artifact. D-01–D-12 remain dispositioned. The separate
[combined performance evidence](PERFORMANCE.md) recovers the targeted
split regression but leaves residual segmentation and unchecked C
reassembly timing for disposition. No target execution is claimed.

## Repeat performance disposition (2026-12-09)

Documentation #244 is merged at `fc2f535559bb54aa61b3328f426f71bcaa1b3680`;
post-merge Linux, Windows and robustness CI passed. The diff from the
combined implementation contains only Markdown. Three repeat matched
campaigns (run 48294046742) establish the hosted disposition in
[PERFORMANCE.md](PERFORMANCE.md): split and segmentation recovered,
no measured allocation regressions, bounded unchecked C11 reassembly
cost and smaller residuals accepted for the hosted gate, Manager
reassembly timing heterogeneous. D-series dispositions remain valid;
no additional production changes or clone scan needed for Markdown-only
reconciliation. Exact-source release and target qualification remain separate.
