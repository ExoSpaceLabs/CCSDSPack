# C11 / C++17 boundary and validation ownership

Status: v2.2 development, deep source audit recorded 2026-11-13. See [v2.2 architecture audit](V2_2_ARCHITECTURE_AUDIT.md) for tracked dispositions and evidence limits.

## Non-negotiable ownership rule

**The C11 protocol core is the single authority for wire-protocol validation.**
The C++17 facade may manage `std::vector`, exceptions/results, configuration
objects, custom user-defined header objects, and lifetime, but must **not**
independently implement CCSDS/PUS range, CRC, packet-length, framing, CUC
width/epoch, or other wire rules.

- **C11:** validates raw spans and protocol fields, performs encode/decode,
  CRC, segmentation, reassembly, and streaming. Caller supplies buffers,
  capacities, output lengths and state. No `malloc`, C++ containers, STL,
  ownership transfer, filesystem, or runtime-dependent allocation.
- **C++:** converts typed inputs to C PODs, allocates/owns return objects,
  selects registered custom header implementations, maps C error statuses,
  enforces object-lifetime and application-specific constraints, and handles
  configuration syntax/types.
- One `serialize()` or `deserialize()` operation should call the C11
  codec's authoritative validation **once**. A separate explicit `validate()`
  method may intentionally invoke a C11 validation API as its *own operation*.
  A separate object setter may validate a prospective object state; it must
  delegate any protocol rule to C11, not duplicate numeric constants.
- No "optimization" may bypass C11 validation, weaken wire requirements, or
  silently alter public error codes/messages. New C status/reason values may
  be needed to preserve specific facade diagnostics.
- Native C consumers, MCU cross-builds, fuzz, sanitizer, C++ negative tests
  and matched benchmarks must continue to pass across refactors.

## A-05 integrated acceptance (2026-12-08)

Baseline: `46bba6e2a50f36c84a974adbbf55bb19acb35377` on develop.
Each focused PR passed its Linux, Windows, Robustness and Doxygen workflows
on its own implementation head. PR #216 combined CI passed on
`ac9ff3f118e8ee61388f90b656479b3ce836d901`, including 178/178 C++ tests.
It was squash-merged to develop at `b29e4fc8f3bb3f980d8547ca410e439dae3849ba`;
the complete diff is identical. Focused PRs #210–#215 were superseded and closed.

| Package | Focused PR / qualified head | Integrated ownership |
| --- | --- | --- |
| A-05.1 | #210 / `e6ad764695bdb8f21b8c4617aa7c345193d1444d` | C11 acknowledgement flags, time reference status and fixed PUS-C identifier width; wide config values checked before narrowing |
| A-05.2 | #211 / `5f5a6821891e78f47428fffbb464426f958f1b39` | C11 packet version, Idle Packet secondary-header flag and nonempty user-data predicates |
| A-05.3 | #212 / `1f55fb6130c936599fe0a31320f8741ec242b075` | C11 sequence-count representability and common masks; continuity/rollover unchanged |
| A-05.4 | #213 / `e7977797ce15b580a43378335e711155e705652c` | C11 identifier/version and sequence-control packing from width-validated fields |
| A-05.5 | #214 / `5d1dc5a0055b6df46e46b03f7ff45001c60ba329` | Protected PUS identifier byte operations, spare validation and bounded TC/TM spans |
| A-05.6 | #215 / `e398ea645f359d0544b74f3ca1029b1444284eca` | Shared CUC numeric/width limits, PUS maximum identifier width and Idle APID constant |

Source integration preserves all non-documentation changes from the six
focused PRs. Overlapping additions to common headers and tests are
combined; no tests are removed. A new integration-only matched benchmark
compares the exact pre-A-05 baseline with the candidate using the existing
protocol benchmark on the same runner. Five complete matched runs were reviewed and accepted: all 21 paired
medians within +/-5%, no allocation regressions across 105 comparisons.
See [performance evidence](PERFORMANCE.md) for variability and limitations.

**Intentional C++ boundaries:** object status, secondary-header presence and
direction, early rejection before callbacks, vector ownership and span
bounds, configuration syntax/types, historical diagnostic mapping and
transactional object assignment. Early preflights share C11 predicates,
but are not removed when their timing preserves public behavior. The
word-packing primitives require validated fields and do not replace checked
codecs. Logical primary-header widths still permit version 0..7; the packet
profile accepts only version zero.

**Protected API compatibility review:** built-in PUS-A/C wire codecs are
unchanged in scope. Legacy protected void append helpers now leave output
unchanged for invalid widths/values, and scalar reads return zero on invalid
span/width or absent identifier; checked parsers return explicit errors.
The supported PUS identifier widths remain 0/1/2/4. Custom derived callers
that relied on three-octet identifiers or truncation must adapt to the
accepted stricter behavior; this is not an ABI change. Empty
no-spare vectors retain their previous behavior. Derived callers requiring
explicit failure must validate before invoking void/scalar helpers.

**Current disposition:** A-05 post-merge implementation CI passed. A-07.1 and A-07.2 are merged; see the sections below. Release source freeze and physical qualification remain separate.

## Boundary audit

| API boundary | Rule ownership | Current classification / action |
| --- | --- | --- |
| CUC `time::serialize` / `deserialize` | C11 CUC codec | PR #188 removed C++ prevalidation. PR #201, incorporated into integration PR #202, adds optional caller-owned bounded C++ CUC encode and borrowed decode while retaining legacy owning vector APIs. Built-in PUS TM wire codecs already use the C11 codec directly; timestamp setter and protected tail helpers now avoid temporary vectors on success. |
| PUS-A and PUS-C TM `serialize` | C11 PUS encode, including tailoring | **Merged via PR #188:** removed the duplicate C++ tailoring preflight; the C encoder checks it. |
| PUS identifier setters and tailoring width helper | C11 PUS identifier-width and fit helpers | **Merged via PR #188:** removed duplicated C++ bit arithmetic using `ccsds_pus_identifier_width_is_valid()` and `ccsds_pus_identifier_fits()`. Setter object state and error translation remain in C++. |
| PUS-A and PUS-C TM `deserialize` | C11 PUS decode, including tailoring | PR #190 removed C++ preflight. Integration PR #202 includes #193, fixing C11 TM output transactionality on late CUC failures and validating sentinel-unchanged output for both PUS-A/C. |
| Explicit PUS tailoring/config load | C11 checks protocol fields; C++ checks config schema | Public `validateTailoring` calls C11. Distinguish independent validation requests from duplicate preflight inside a codec operation. |
| `Header::setData` and primary-header setters | C11 `ccsds_primary_header_validate_ex` identifies first invalid field; C++ retains state transition and error mapping | **Implemented in PR #189**: removes C++ range constants; C++ maps the C11 field reason into the existing messages and keeps atomic assignment, INVALID recovery and IDLE transitions. |
| `Packet` contiguous/split parse | C11 packet_view / packet_parts | **Consolidated** by PR #184; #241 shares the validated borrowed C11-to-C++ view adapter and copies directly to staged owning DataField. Distinct contiguous/split length and API contracts remain. The C++ object factory and secondary-header selection stay C++. |
| `Validator` packet and PUS coherence | C11 validation core | Integration PR #202 includes #195 per-Packet CRC16 policy and #197 RTTI-free typed PUS dispatch. Manager inspection now uses stateless validation (#196), while sequence-aware ingest still advances validator state. A-07.1 removes temporary CRC aggregation via #218; the two secondary-header serializations retain custom virtual-call semantics. |
| Manager segmentation, reassembly, stream | C11 segmentation/reassembly/stream core | C++ packet collection, policy, indexing and ownership remain legitimate. Integration PR #202 addresses A-03 read-state mutation and A-04 subtype casting; A-05 identifier packing is consolidated by merged PR #216; A-08 count narrowing was resolved by PR #208. #243 copies the C11-planned nonempty span directly into the owning Packet, without a temporary chunk vector. Collection and sequence commit remain transactional. |
| Packet `update` / `serialize` / Manager readback | C11 finalization owns length/CRC, C++ owns optional custom callback and manual packet policy | Integration PR #202 includes #199 guarded CRC finalization/cache coherency for mutable aliases, manual stale-length/CRC rejection, and callback-free `Packet::serializeSnapshot() const` for Manager readback. Explicitly invoked third-party custom-header update callbacks remain side-effectful and not failure-transactional. |
| PUS runtime classification / clone | RTTI-free typed PUS virtual views, concrete clone dispatch | Integration PR #202 includes #197: typed `asPusHeader()`, `asTc()`, `asTm()` views and concrete final PUS cloning. Unsupported custom PUS-like classes fail explicitly instead of unsafe downcasting. |
| `DataField` capacity and registered headers | C++ object/container state | Integration PR #202 includes #194 checked null and overflow-safe raw-buffer handling while preserving C++ capacity and custom-header policy. The C++ configured maximum remains distinct from the full C11 data-field wire representability (A-12). |
| CRC16 utility | C11 CRC | C++ wrapper delegates to C11; no second polynomial implementation. |

## A-07.1 Validator CRC span acceptance

Use the C11 incremental CRC state across a six-octet stack primary header,
the existing serialized secondary header and a borrowed application-data
view. Apply the Packet's configured final XOR once after the last span.
Do not concatenate vectors, copy application bytes, refresh custom-header
callbacks or recompute the Packet's stored CRC. Preserve the existing
secondary-header serialization calls and report ordering, including invalid
primary-header handling. A separate PUS coherence serialization remains
intentional in this narrow candidate; no changes to custom codec contracts.
Independent non-default CRC vectors and per-span mutation tests added.
PR #218 passed all four hosted workflows and was merged at
`13bd0f77fbb7e6b894274ad26c77a82d78ebdf4e`. Five full matched runs
confirmed 6 -> 2 allocations/op and 800 -> 10 allocated bytes/op for
Validator, median paired execution time -2.234%, no allocation regressions.
See [performance evidence](PERFORMANCE.md).

## A-07.2 checked PUS sizing acceptance

PR #219 at `204a0d1459f1513938abd2d6e2b9eb4285808283` retains public
checked size APIs and uses private C11 size helpers after tailoring checks
in PUS-A TC and PUS-A/C TM encode/decode. All six affected direct codec
paths improved in five paired runs (30/30), with median time reductions
20.16–49.98%. Public diagnostics and failure-atomic caller state have
regression coverage. Nested CUC validation remains intentional; removal
would need a separately justified checked-boundary design and evidence.
See [PERFORMANCE.md](PERFORMANCE.md).

## Gate for future C/C++ boundary PRs

A PR touching a C11/C++ codec boundary must explain **which check has one
owner**, why any remaining C++ guard is object-specific, and test at least
one successful wire vector and each preserved error category. Reviewers
should reject independent reimplementations of C11 validation constants.

The [deep v2.2 audit](V2_2_ARCHITECTURE_AUDIT.md) records the historical
findings and later integration dispositions. A-01..A-04 and A-11 were
resolved via PR #202; A-05 and A-07 implementation acceptance is recorded. Combined hosted CI passed on `3ef635213f2bd1f316297da137947b0a8d1c5d47`; see [matched performance](PERFORMANCE.md) for the three-campaign hosted timing disposition. The checked C11 header and capacity guards remain mandatory even when sequence-continuity checking is disabled. Final source freeze and physical hardware qualification
are separate release gates.
