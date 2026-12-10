# CCSDSPack performance evidence

## Reading this record

The [latest v2.2 repeated hosted disposition](#v22-repeated-hosted-performance-disposition-2026-12-09) is the authoritative pre-freeze timing and allocation summary. It includes three matched campaigns, 15 pairs per scenario and baseline, and 840 paired observations. The [v2.2 roadmap](V2_2_ROADMAP.md) records the qualification gates. Earlier sections preserve the measured baselines and intermediate optimization evidence for their exact source revisions.

- [v2.1 matched release comparison](#final-matched-v20-main-versus-v21-candidate)
- [v2.2 release-wide pre-freeze comparison](#v22-pre-freeze-release-wide-matched-protocol-campaign-2026-12-09)
- [v2.2 combined split and segmentation results](#v22-integrated-split-and-segmentation-remediation-2026-12-09)


This document records repeatable performance and ownership evidence for the v2.1 C-core
transition. It is not a promise that hosted-runner wall-clock timings remain numerically
stable between machines or toolchains.

The acceptance rules are architectural:

- low-level C packet inspection performs zero heap allocations;
- returned packet/data-field/PEC spans alias the caller-owned input;
- no mandatory packet or payload byte copy is performed by the C view;
- wire and error behavior remains covered by the regression/conformance suite.

Timing measurements are evidence used to detect trends and guide migration work. They are
not hard CI thresholds.

## Harness

Build manually with:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCCSDSPACK_BUILD_BENCHMARKS=ON
cmake --build build --target CCSDSPack_packet_benchmark -- -j
./build/bin/CCSDSPack_packet_benchmark
```

The harness compares two public paths:

- `c_zero_copy`: `ccsds_packet_view_parse()` over caller-owned bytes.
- `cpp_owning_raw`: `ccsds::buffer::deserializeBounded(Packet&, uint8_t*, size)`.

The C++ path is intentionally measured as an owning `Packet` parse. In v2.1 the raw-buffer
adapter is pointer-native and no longer materializes the complete input in a bridge vector.
The owning `Packet` still copies state it must retain. The C path validates framing and returns
non-owning views, so the two paths deliberately provide different ownership semantics.

Allocation accounting overrides the benchmark executable's global `operator new` /
`operator new[]` while the measured operation runs. Setup, packet construction and warmup
are outside the measured region.

`raw_adapter_bridge_copy_bytes_per_op` records only the transport-adapter bridge copy:

- C view: 0 bytes because returned spans alias the original buffer.
- v2.1 C++ raw adapter: 0 bytes because bounded parsing is pointer-native.

Owned C++ state still copies bytes it must retain; those costs are visible in allocation and
timing measurements rather than being mislabeled as an adapter bridge copy.

## Initial hosted baseline

Recorded from GitHub Actions Linux run **36698707271**, Ubuntu `ubuntu-latest`
(**Ubuntu 24.04.5 LTS**) on 2026-09-30. The uploaded performance artifact was
`ccsdspack-performance-4982985fcab923fea040ae2518d6dad3c524c011`.

### Packet error control disabled

| Packet bytes | C zero-copy ns/op | C allocs/op | C allocated bytes/op | C++ owning ns/op | C++ allocs/op | C++ allocated bytes/op | Minimum C++ input copy | C++/C time ratio |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 11.64 | 0 | 0 | 279.25 | 9 | 492 | 64 | 23.99x |
| 256 | 11.54 | 0 | 0 | 271.30 | 9 | 1,452 | 256 | 23.51x |
| 1,024 | 11.36 | 0 | 0 | 319.93 | 9 | 5,292 | 1,024 | 28.16x |
| 8,192 | 11.50 | 0 | 0 | 4,334.91 | 9 | 41,132 | 8,192 | 376.95x |
| 32,768 | 11.38 | 0 | 0 | 15,492.77 | 9 | 164,012 | 32,768 | 1,361.40x |

The C inspection time is approximately size-independent here because no packet-wide operation
is requested: the parser reads the fixed primary header, validates the declared bounds and
returns spans. The existing C++ path must materialize/own packet content, so its cost grows
with packet size.

### CRC16 enabled

| Packet bytes | C zero-copy ns/op | C allocs/op | C allocated bytes/op | C++ owning ns/op | C++ allocs/op | C++ allocated bytes/op | Minimum C++ input copy | C++/C time ratio |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 489.53 | 0 | 0 | 743.00 | 11 | 554 | 64 | 1.52x |
| 256 | 2,033.77 | 0 | 0 | 2,328.28 | 11 | 1,706 | 256 | 1.14x |
| 1,024 | 8,321.29 | 0 | 0 | 8,606.53 | 11 | 6,314 | 1,024 | 1.03x |
| 8,192 | 66,402.12 | 0 | 0 | 71,406.91 | 11 | 49,322 | 8,192 | 1.08x |
| 32,768 | 264,158.92 | 0 | 0 | 284,915.82 | 11 | 196,778 | 32,768 | 1.08x |

CRC16 necessarily scans the packet, so CRC computation dominates both paths at larger sizes.
The C implementation still preserves the architectural advantage: zero heap allocation and
no packet/payload materialization.

## How this baseline is used

For each subsequent C-core migration slice:

1. Preserve byte-for-byte wire equivalence and existing error behavior.
2. Keep low-level C codecs caller-buffer based and allocation-free.
3. Extend this harness when a migrated operation has a meaningful before/after comparison.
4. Record hosted timing trends without turning machine-noise into a release gate.
5. Record MCU text/data/bss changes for release candidates and hardware validation builds.

The matched comparison now covers packet inspection/parsing, public packet serialization,
PUS-A/PUS-C encode/decode, numeric CUC encode/decode, structured Validator execution,
Manager segmentation/stream-load/reassembly, isolated CRC16 throughput, allocation
behavior, and Cortex-M7 retained text. The benchmark source for the broader protocol
comparison is compiled unchanged against v2.0 and v2.1 to keep the public-operation
comparison apples-to-apples.

Performance changes do not relax CCSDS/ECSS wire-format or conformance requirements.
Independent fixed vectors, negative fixtures, structured-validation evidence, sanitizers,
fuzzing, and hardware/native target validation remain authoritative for correctness.


## Final matched v2.0 main versus v2.1 candidate

A final comparison was run with **both implementations built back-to-back on the same
Ubuntu 24.04 GitHub Actions runner**, using GCC 13.3.0, Release builds, identical benchmark
source, packet vectors, iteration counts, and allocation instrumentation.

Compared commits:

- v2.0 `main`: `4e198ae4c7f730737d78c1ea2f71ec3ce42ca7eb`
- v2.1 candidate after PR #154: `e87c292d86aaf21dad5a15480d7c52825fc648db`

Matched hosted comparison run: **36779670450**.

### C++ owning raw parse

Packet error control disabled:

| Packet bytes | v2.0 main ns/op | v2.1 ns/op | Speedup | Allocations/op main -> v2.1 | Allocated bytes/op main -> v2.1 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 257.66 | 160.70 | 1.60x | 9 -> 3 | 492 -> 242 |
| 256 | 272.94 | 169.79 | 1.61x | 9 -> 3 | 1,452 -> 434 |
| 1,024 | 326.42 | 189.53 | 1.72x | 9 -> 3 | 5,292 -> 1,202 |
| 8,192 | 15,060.76 | 3,143.02 | 4.79x | 9 -> 3 | 41,132 -> 8,370 |
| 32,768 | 70,982.53 | 23,059.30 | 3.08x | 9 -> 3 | 164,012 -> 32,946 |

CRC16 enabled:

| Packet bytes | v2.0 main ns/op | v2.1 ns/op | Speedup | Allocations/op main -> v2.1 | Allocated bytes/op main -> v2.1 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 765.17 | 643.95 | 1.19x | 11 -> 3 | 554 -> 240 |
| 256 | 2,285.69 | 2,153.79 | 1.06x | 11 -> 3 | 1,706 -> 432 |
| 1,024 | 8,318.59 | 8,145.17 | 1.02x | 11 -> 3 | 6,314 -> 1,200 |
| 8,192 | 76,273.82 | 66,979.96 | 1.14x | 11 -> 3 | 49,322 -> 8,368 |
| 32,768 | 302,727.44 | 267,361.07 | 1.13x | 11 -> 3 | 196,778 -> 32,944 |

The no-CRC owning parse is 1.6x to 4.8x faster in this matched run, with allocations reduced
from nine to three. When CRC16 is active, packet-wide checksum scanning dominates runtime,
but v2.1 still reduces allocations from eleven to three and allocated bytes by roughly
57–83% across the measured packet sizes.

### C++ packet serialization

The same run also compares the public vector-returning `Packet::serialize()` API.

For already-finalized packets, v2.1 needs one allocation for the final returned packet
buffer; v2.0 main needs three. Examples:

| Mode | Packet bytes | PEC | v2.0 main ns/op | v2.1 ns/op | Allocations/op main -> v2.1 | Allocated bytes/op main -> v2.1 |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| cached | 64 | none | 94.39 | 65.82 | 3 -> 1 | 128 -> 64 |
| cached | 1,024 | none | 104.32 | 82.77 | 3 -> 1 | 2,048 -> 1,024 |
| cached | 32,768 | none | 1,965.77 | 1,197.28 | 3 -> 1 | 65,536 -> 32,768 |
| cached | 64 | CRC16 | 97.90 | 64.91 | 3 -> 1 | 126 -> 64 |
| cached | 32,768 | CRC16 | 11,865.03 | 11,875.56 | 3 -> 1 | 65,534 -> 32,768 |

For forced re-finalization before every serialization, v2.1 removes the aggregate
DataField temporaries and keeps the public vector-returning API to one allocation:

| Packet bytes | PEC | v2.0 main ns/op | v2.1 ns/op | Allocations/op main -> v2.1 | Allocated bytes/op main -> v2.1 |
| ---: | --- | ---: | ---: | ---: | ---: |
| 64 | none | 144.75 | 103.49 | 4 -> 1 | 186 -> 64 |
| 1,024 | none | 164.10 | 130.87 | 4 -> 1 | 3,066 -> 1,024 |
| 8,192 | none | 533.65 | 368.83 | 4 -> 1 | 24,570 -> 8,192 |
| 32,768 | none | 3,077.04 | 1,247.67 | 4 -> 1 | 98,298 -> 32,768 |
| 64 | CRC16 | 660.76 | 607.04 | 6 -> 1 | 250 -> 64 |
| 32,768 | CRC16 | 279,024.05 | 266,674.66 | 6 -> 1 | 131,066 -> 32,768 |

CRC16 again dominates large packets, so the main serialization gain there is elimination of
heap churn and intermediate buffers rather than a large wall-clock ratio.

### Broader protocol-operation comparison

Issue #163 was completed with a second matched run using one identical benchmark source
compiled against both public C++ APIs. The final comparison was executed on Ubuntu 24.04
with GCC 13.3.0 and CMake 3.31.6.

Compared revisions:

- v2.0 main: `4e198ae4c7f730737d78c1ea2f71ec3ce42ca7eb`
- v2.1 candidate: `196d151b4d29ffeff3f5e407148e7bc346342872`
- Linux workflow run: **37327782791**
- performance artifact: `ccsdspack-performance-d238f828616dbe8a1d0180ebf5149ab2057dc1cf`

The matched benchmark source SHA-256 was
`72d77fdc598bcbcf9b3bf0199d26b4d0458f1a41be9a04fd72ce09533f508d57`.

| Operation | Variant | v2.0 ns/op | v2.1 ns/op | Speedup | Allocations/op v2.0 -> v2.1 | Allocated bytes/op v2.0 -> v2.1 |
|---|---|---:|---:|---:|---:|---:|
| CRC16 | 64 B | 427.45 | 434.87 | 0.983x | 0 -> 0 | 0 -> 0 |
| CRC16 | 1,024 B | 6,974.58 | 6,977.81 | 1.000x | 0 -> 0 | 0 -> 0 |
| CRC16 | 32,768 B | 223,521.36 | 223,483.77 | 1.000x | 0 -> 0 | 0 -> 0 |
| CUC encode | explicit 4 coarse / 2 fine | 21.43 | 30.92 | 0.693x | 1 -> 1 | 7 -> 7 |
| CUC decode | explicit 4 coarse / 2 fine | 10.05 | 12.94 | 0.777x | 0 -> 0 | 0 -> 0 |
| PUS-A TC encode | fixed representative header | 75.85 | 33.99 | 2.232x | 4 -> 1 | 15 -> 5 |
| PUS-A TC decode | fixed representative header | 18.57 | 14.96 | 1.241x | 0 -> 0 | 0 -> 0 |
| PUS-A TM encode | timestamp-tailored | 92.99 | 61.36 | 1.515x | 4 -> 1 | 29 -> 13 |
| PUS-A TM decode | timestamp-tailored | 56.64 | 35.24 | 1.607x | 1 -> 0 | 7 -> 0 |
| PUS-C TC encode | fixed representative header | 75.87 | 25.35 | 2.993x | 4 -> 1 | 15 -> 5 |
| PUS-C TC decode | fixed representative header | 14.16 | 9.60 | 1.475x | 0 -> 0 | 0 -> 0 |
| PUS-C TM encode | timestamp-tailored | 85.03 | 52.89 | 1.608x | 4 -> 1 | 36 -> 14 |
| PUS-C TM decode | timestamp-tailored | 49.53 | 31.97 | 1.549x | 1 -> 0 | 7 -> 0 |
| Validator | PUS-C TC + CRC16, 256 B | 2,321.32 | 2,333.53 | 0.995x | 14 -> 6 | 832 -> 800 |
| Manager segmentation | 4,096 B -> 256 B packets | 3,738.77 | 3,893.15 | 0.960x | 148 -> 148 | 22,792 -> 22,792 |
| Manager stream load | 4,096 B from 256 B packets | 50,134.02 | 45,586.59 | 1.100x | 558 -> 396 | 117,583 -> 56,279 |
| Manager reassembly | 4,096 B from 256 B packets | 649.27 | 396.70 | 1.637x | 24 -> 1 | 18,901 -> 4,096 |

Interpretation:

- PUS encode/decode materially improves across every measured PUS-A/PUS-C case.
- Manager reassembly and stream loading materially improve, especially in allocation pressure.
- Isolated CRC16 throughput is effectively unchanged at meaningful packet sizes.
- Validator wall-clock timing is effectively flat while allocation count is reduced.
- The measured Manager segmentation path is about 4% slower in this hosted run with unchanged
  allocation behavior; that small wall-clock delta is retained as evidence rather than treated
  as a hard regression threshold.
- The C++ CUC wrapper is the clear measured regression: encode is about 31% slower and decode
  about 22% slower in this final run. Issue #166 tracks focused removal of redundant/delegation
  overhead without changing CCSDS 301.0-B-4 wire or error semantics.

These results demonstrate real performance improvements from the C-core transition, but not a
universal speedup. The largest gains align with the intended architectural changes: fewer
temporary buffers, fewer allocations, and caller-buffer-oriented protocol mechanics.

### Cortex-M7 linked footprint

The same v2.0 public MCU compile probe was compiled against both implementations with:

```text
-Os -ffunction-sections -fdata-sections
-fno-exceptions -fno-rtti
-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
```

The probe was relocatably linked against each static library. Without section garbage
collection the retained text was 46,751 bytes for v2.0 and 55,714 bytes for v2.1.

With `--gc-sections` rooted at the probe entry point, which better approximates the final
embedded link:

| Variant | text | data | bss | total |
| --- | ---: | ---: | ---: | ---: |
| v2.0 main | 36,238 | 0 | 0 | 36,238 |
| v2.1 | 40,166 | 0 | 0 | 40,166 |

The matched probe therefore retains **3,928 additional text bytes (+10.8%)** in v2.1.
This is tracked as an explicit embedded cost of the broader C-core implementation rather
than hidden behind archive-size comparisons. Physical STM32 validation was subsequently completed on the tested
release-candidate source; see `docs/V2_HARDWARE_VALIDATION.md`.

MCU comparison with garbage collection was recorded in run **36779957111**.

## v2.1 interpretation

Across the complete matched characterization, the v2.1 transition meets the primary
allocation/copy-reduction goals and improves most measured packet/PUS/Manager paths:

- pure-C packet inspection remains allocation-free and zero-copy;
- the existing C++ raw parse path is materially faster than v2.0 main;
- C++ parse allocations fall from 9/11 to 3;
- vector-returning serialization falls to one allocation and removes aggregate DataField
  temporaries;
- PUS-A/PUS-C encode/decode is faster across every measured case;
- Manager stream load and reassembly are faster with substantially lower heap traffic;
- isolated CRC16 throughput is effectively unchanged;
- Validator timing is effectively flat while allocations fall;
- numeric CUC encode/decode is a documented regression tracked in issue #166.

The tradeoff measured so far is Cortex-M7 code size: the identical garbage-collected public
consumer retains about 3.9 KiB more text than v2.0. That footprint is small in absolute terms
but is retained as a release metric and should be checked against the physical STM32 build.


## Repeated matched protocol-surface run

The protocol-surface characterization above was repeated in Linux workflow run
**37328278762**, using the same `test/performance/protocol_benchmark.cpp`
source and matched v2.0/v2.1 toolchains. This is corroborating measurement
evidence, not a separate operation or feature set; the first full comparison
table above is the canonical numerical summary.

The repeat run showed the same direction of change: PUS encode/decode and
Manager load/reassembly improved, CRC16 and Validator timing remained near
neutral, and CUC plus Manager segmentation remained slower than v2.0 in the
measured hosted cases. Expected timing variation between runs must not be
misrepresented as a new semantic or release change.

The benchmark does not establish CCSDS/ECSS correctness. Fixed independent
wire vectors, negative conformance fixtures, the acknowledgement matrix,
structured validation, sanitizer/fuzz gates, and real-target acceptance are
the release correctness evidence.

## Coverage boundary

The timing ratios in this document are claims about the specific measured operations and
matched run conditions, not a claim that C is inherently faster than C++ or that every
v2.1 protocol operation is faster than v2.0. The architectural gains come from removing
copies, reducing heap traffic, exposing caller-owned buffers/views, and consolidating wire
mechanics in the C core. The broader cross-version characterization requested by issue #163 is complete. Issue #166
tracks the remaining focused CUC optimization opportunity.

## v2.2 split-buffer validation refactor (issue #182, PR #184)

**Pre-release characterization, not v2.2 physical qualification.** The
Ubuntu 26.04 CI matched run
[40203735012](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40203735012)
built the identical `test/performance/protocol_benchmark.cpp` source against
both implementations with one host compiler and identical Release flags:

- **Before:** `132cd3ac37b3f65db69c5b9067a82498fc268167` (`develop` before PR #184).
- **After:** `17a000c1868720a4dc928386f356dfe373d975aa` (qualified hosted-code candidate).
- The matched runner's generic labels `v2.0` and `v2.1` are only
  benchmark filenames; the actual comparison is between the **two v2.2
  commits listed above**, as recorded in `metadata.txt`.

| C++ split-buffer deserialize | Before (ns/op) | After (ns/op) | Allocations before → after | Bytes allocated before → after |
| --- | ---: | ---: | ---: | ---: |
| CRC16, 64-byte payload | 726.49 | 716.65 | **7 → 5** | 452 → 376 |
| CRC16, 1024-byte payload | 8,333.23 | 8,239.81 | **7 → 5** | 4,292 → 3,256 |
| No CRC, 64-byte payload | 154.39 | 168.15 | 5 → 5 | 376 → 376 |
| No CRC, 1024-byte payload | 208.73 | 230.09 | 5 → 5 | 3,256 → 3,256 |

The C-only split-span validator introduces **no allocations**; the C++
adapter's owned result still allocates. Moving split-buffer CRC directly
into the C11 state updater eliminated the previously aggregated temporary
CRC-input vector (two allocations per call in the measured C++ path).
CRC-enabled latency was essentially unchanged/slightly improved, while
CRC-disabled split-buffer parsing was **about 9–10% slower** on these tiny
hosted operations. These absolute differences (approximately 14–21 ns/op)
are a documented tradeoff, **not** a claim of universal improvement.

Matched unstripped Linux shared-library file sizes:

| Library | Before | After | Delta |
| --- | ---: | ---: | ---: |
| C11 core (`libccsdspack_c.so`) | 56,616 B | 60,824 B | +4,208 B |
| C++ layer (`libccsdspack.so`) | 546,536 B | 542,672 B | -3,864 B |
| **Combined** | **603,152 B** | **603,496 B** | **+344 B** |

These are hosted **DSO file sizes**, not a Cortex-M7 garbage-collected
firmware footprint. Physical STM32/Pi acceptance, MCU linker sizes and the
frozen version bump remain future v2.2 release gates.

The refactor's engineering goal was **one authoritative C11 packet policy
for contiguous and discontiguous inputs**, while retaining C++ diagnostics and
transactional failure guarantees. Tests include C-only malformed/CRC/Idle
vectors, a 1:1 split-versus-contiguous fuzzer, C++ message/error-code
regressions, installed C consumers, ASan/UBSan and hosted CI.

## v2.2 CUC C11 codec vs C++ wrapper path profile (issue #166)

The v2.1 CUC regression was investigated without changing any production
codec or wrapper source. [Linux CI run 40205255656](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40205255656),
Ubuntu 26.04, benchmark commit `94707a67aaa7935bf4fc14942a012a76b6da71bd`,
measured the *same* explicit basic CUC layout (4 coarse + 2 fine octets,
CCSDS-1958 epoch) in C11 and C++17 on the same host process.

All values below are the **median of seven batches**, each 200,000 iterations
after warmup. The benchmark's overridden `operator new` tracks allocations
in the measured operation. The source is
`test/performance/cuc_path_benchmark.cpp`, built only with
`CCSDSPACK_BUILD_BENCHMARKS=ON`.

| Path | Median ns/op | Allocations/op | Allocated bytes/op |
| --- | ---: | ---: | ---: |
| C11 configuration validation alone | 2.707 | 0 | 0 |
| C11 encoded-size lookup | 2.469 | 0 | 0 |
| C11 encode into caller-supplied stack buffer | **11.733** | **0** | **0** |
| Create owning C++ 7-byte vector only | 13.831 | 1 | 7 |
| C11 encode into newly allocated vector | 19.359 | 1 | 7 |
| C++ `time::serialize()` wrapper | **27.894** | **1** | **7** |
| C11 decode to caller-owned numeric structure | **9.863** | **0** | **0** |
| C++ `time::deserialize()` wrapper | **21.110** | **0** | **0** |

**Observations (not a causal proof):**

- For hot/bare-metal paths with caller-owned storage, the C11 API avoids the
  vector allocation and gives the shortest encode path (about 11.7 ns vs
  27.9 ns for C++ convenience encoding in this run).
- The owning vector construction is a significant cost. A direct C11 encode
  *into an allocated vector* still measures about 8.5 ns faster than the
  current C++ wrapper; this residual includes result construction, duplicate
  validation/size work and wrapper/delegation overhead.
- C11 decode and C++ decode both allocate **zero**. The 9.9 ns vs 21.1 ns
  gap therefore cannot be blamed on allocation. Result-wrapper/translation
  and dynamic-library call boundaries are plausible contributors, not
  separately established causes.
- The prior [PR #183](https://github.com/ExoSpaceLabs/CCSDSPack/pull/183)
  removed duplicate validation in an experiment but **did not improve
  matched performance** against the frozen v2.1 baseline. It was closed
  without merging. This result still stands and prevents treating the
  inferred overhead as a validated optimization.

Timing components in independent loops are **not additive** and do not
directly predict end-to-end latency. The differences are tens of nanoseconds
and depend on the toolchain and shared-library linkage. No protocol semantics
were changed; wire/error regression evidence remains governed by the existing
C11/C++ tests, sanitizers and fixed vectors.

**Disposition (historical v2.1):** the vector-returning C++ CUC wrapper retains
its owning allocation and published performance regression. No compliant
rewrite of the basic C11 codec was justified by this evidence.

### v2.2 integrated: optional C++ caller-owned CUC adapter (#166, PR #202)

Focused PR #201, squash-integrated by PR #202 into `develop` at
`aefadba71fd682545fbf5403f75d1cf6ad5fafe9`, adds C++17 overloads for
`serialize(value, config, uint8_t*, capacity)` and
`deserialize(const uint8_t*, size, config)`. They call the same C11
CUC encode/decode functions as the owning C++ methods and preserve their
existing error translation. No time-code wire representation, supported
epoch, P-field policy or width changes.

`test/performance/cuc_path_benchmark.cpp` profiles
`cpp_bounded_encode_caller_buffer` and
`cpp_bounded_decode_borrowed_buffer` in the **same process** as the C11
and legacy C++ variants, including heap-allocation instrumentation.
This is a new **non-owning** interface, so latency differences versus
the owning-vector method are ownership differences, not evidence
that the original vector-returning API became faster.

The CUC microbenchmark's **same-process** candidate run on GitHub Actions
Ubuntu 26.04 at `4b61e85fb938ffc6a02d666ac346e96b2c6be0e7`
([Linux run 43441835419](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/43441835419),
`build-and-test (ubuntu-26.04)`) measured medians across 7 batches of
200,000 iterations, with allocation tracking enabled:

| Same-process path | Median ns/op | Allocations/op | Bytes allocated/op |
| --- | ---: | ---: | ---: |
| C11 encode into caller buffer | 7.292 | 0 | 0 |
| C++17 bounded encode into caller buffer | **11.921** | **0** | **0** |
| Existing C++17 owning-vector encode | 26.093 | 1 | 7 |
| C11 decode from caller buffer | 4.466 | 0 | 0 |
| C++17 bounded decode from borrowed buffer | 13.978 | 0 | 0 |
| Existing C++17 vector-argument decode | 13.991 | 0 | 0 |

This supports a **2.19× improvement in the encode operation** when callers
choose the *new bounded C++ API* instead of the owning-vector API, and removes
one output allocation. It does **not** show an improvement in existing
vector-returning C++ encoding; the old method was retained without changes.
The two C++ decode paths are indistinguishable at this measurement
precision. Decoding external borrowed buffers may avoid vector construction
performed by a caller, but this benchmark does not include such setup costs.

### PUS TM internal timestamp and tail helpers

Prior to this optimization, `TmSecondaryHeader::setTimestamp()` called the
owning `time::serialize(value, config)` and discarded its encoded vector:
a heap allocation per successful timestamp update in the basic CUC subset.
It now validates with the bounded `time::serialize(value, config, data, capacity)`
into an eight-octet local array, **without changing** the public setter,
its error categories/messages, or successful field values.

The protected `appendTmTail()` and `parseTmTail()` helpers also now use
bounded CUC operations instead of temporary encoded/sliced CUC vectors.
The helpers preserve size/spare/P-field errors and now avoid partial
destination/timestamp mutation if CUC decoding fails. The built-in
PUS-A/PUS-C TM wire serializers and deserializers already call the
C11 PUS TM codecs, which delegate time encoding directly to C11 CUC;
those hot paths are **not** claimed to have gained from this setter change.

The benchmark `cpp_pus_a_tm_set_timestamp` and
`cpp_pus_c_tm_set_timestamp` cases report same-process timing,
allocations and allocated bytes under successful updates.

The [Ubuntu 26.04 implementation CI run #43446881949](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/43446881949)
on source commit `7d0f72f00191bab37852d1e2a01637d456d93d1f`
recorded these **same-process** medians over seven batches of 200,000
iterations, following warmup. Success-path allocation counts were
measured using the benchmark's tracked global `operator new`.

| Operation | Median ns/op | Allocations/op | Allocated bytes/op |
| --- | ---: | ---: | ---: |
| C11 CUC caller-owned encode | 10.107 | 0 | 0 |
| C++17 bounded CUC encode | 13.339 | 0 | 0 |
| C++17 owning-vector CUC encode | 28.980 | 1 | 7 |
| **PUS-A TM setTimestamp() (new)** | **15.248** | **0** | **0** |
| **PUS-C TM setTimestamp() (new)** | **15.252** | **0** | **0** |

The previous setter called the owning CUC encode, which allocated a
temporary vector, and then discarded it. The new success path does not
allocate. The standalone vector API still allocates as designed.
The old setter was **not** separately timed under this same benchmark;
no exact setter before/after latency multiplier is claimed. Error
diagnostic construction may still allocate on failure.

These numbers are not grounds to infer end-to-end packet speedups;
the built-in PUS-A/C TM wire encoders already used the C11 codec
directly.

The 7.292 ns C11 encode figure is faster than the 11.733 ns historical
C11 baseline; this is **not** evidence of changed C11 implementation,
because CI runners and conditions vary. Only within-run comparisons are
suitable for evaluating this additive API. Cross-PR matched v2.2
performance acceptance and source-frozen hardware qualification remain
separate gates.

Acceptance requires fixed CCSDS 301.0-B-4 §3.2.2 vectors, all 64
supported basic CUC layouts, negative P-field/size/config/overflow
cases, no output-buffer mutation on error, and unchanged C11 tests,
C++ legacy byte/error compatibility, Linux/Windows, sanitizers and MCU
cross-builds. These gates were **met** for the merged `develop` source
`aefadba71fd682545fbf5403f75d1cf6ad5fafe9`: PR #202 exact-head
Linux/Windows/ASan/UBSan/fuzz/Doxygen PASS; post-merge `develop` Linux
[43453537008](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/43453537008),
Windows [43453536922](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/43453536922)
and Robustness [43453536808](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/43453536808)
PASS, with 166/166 C++ unit tests on Ubuntu 24.04 and standalone H755
firmware cross-build PASS. Issue #166 was closed for the **approved dual-API
design**. The original vector-returning convenience encoder remains
allocating and is intentionally not claimed to be accelerated.

These measurements are hosted and not a matched, physically validated
v2.2 release benchmark. Hardware and final source-freeze gates remain.

## v2.2 A-05 integrated protocol-authority acceptance (2026-12-08)

PR #216 was squash-merged to develop at
`b29e4fc8f3bb3f980d8547ca410e439dae3849ba`. Its complete diff matches the
qualified PR head. The accepted protected-helper compatibility tightening
is recorded in [the boundary audit](C_CPP_BOUNDARY.md).

Five full matched protocol benchmarks compared the exact pre-A-05 baseline
`46bba6e2a50f36c84a974adbbf55bb19acb35377` against the integration head
`ac9ff3f118e8ee61388f90b656479b3ce836d901`, using Ubuntu 26.04 x86_64,
GCC 15.2.0, CMake 4.5.1 and benchmark SHA-256
`b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`.

- Run 1: [Linux CI 48064466137](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48064466137),
  job 147470733032.
- Runs 2–5: [matched repetitions 48066338166](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48066338166),
  jobs 147477228694, 147477228218, 147477228751, 147477228815 respectively.
  The performance-only workflow branch pins the implementation and benchmark
  source; it is not part of the production merge.
- All five jobs completed, with all 21 comparison rows each; original raw
  comparison CSVs, metadata and footprint files were uploaded to Actions.
  Artifacts have finite retention. The table below preserves the paired
  statistics independently of artifact availability.

Each entry is the per-run percentage change `100*(candidate_ns/baseline_ns-1)`.
The median, mean and sample standard deviation are across the five paired
changes, not the ratio of separately aggregated absolute timings.
Negative is faster. Values rounded to two decimals.

| Operation | Median % | Mean % | Sample SD (pp) | Min % | Max % |
| --- | ---: | ---: | ---: | ---: | ---: |
| CRC16 64 B | -0.06 | 0.42 | 1.04 | -0.68 | 1.97 |
| CRC16 1024 B | -0.03 | 1.09 | 2.73 | -0.28 | 5.97 |
| CRC16 32768 B | -0.24 | -0.27 | 0.22 | -0.51 | 0.01 |
| CUC encode | 0.34 | 12.00 | 26.01 | -3.40 | 58.24 |
| CUC decode | 0.25 | 5.49 | 12.31 | -0.85 | 27.48 |
| Manager segmentation | -0.12 | -0.77 | 2.07 | -4.02 | 1.23 |
| Manager reassembly | -2.20 | 1.07 | 7.21 | -5.26 | 12.72 |
| Manager stream load | 0.61 | 0.86 | 1.94 | -1.07 | 4.10 |
| Split CRC 64 B | 0.45 | 0.87 | 1.16 | -0.04 | 2.76 |
| Split CRC 1024 B | 0.17 | 0.45 | 0.76 | -0.17 | 1.74 |
| Split no CRC 64 B | 2.78 | 3.12 | 3.43 | -1.91 | 6.46 |
| Split no CRC 1024 B | -4.16 | 9.93 | 26.51 | -8.54 | 53.94 |
| PUS-A TC encode | 0.31 | 7.99 | 17.92 | -1.06 | 40.02 |
| PUS-A TC decode | 3.41 | 7.64 | 21.10 | -12.24 | 41.66 |
| PUS-A TM encode | 2.78 | 11.52 | 26.15 | -4.82 | 57.94 |
| PUS-A TM decode | -0.73 | 10.37 | 28.09 | -5.98 | 60.37 |
| PUS-C TC encode | 1.94 | 8.27 | 18.45 | -6.55 | 39.08 |
| PUS-C TC decode | 3.12 | 6.38 | 17.77 | -9.70 | 35.90 |
| PUS-C TM encode | -0.13 | 9.38 | 24.12 | -4.57 | 52.38 |
| PUS-C TM decode | -0.25 | 11.85 | 30.09 | -4.04 | 65.59 |
| Validator | 0.26 | 0.54 | 1.43 | -0.69 | 2.91 |

Run 2 showed correlated timing excursions across multiple short operations.
Runner interference is plausible but not demonstrated; no data was excluded.
The five-run paired median is a robust descriptive measure, not a proof of
equivalence, statistical significance, worst-case latency or WCET.
All 21 medians were within +/-5% (an analytical review reference, not a
pre-agreed normative acceptance limit). Small-packet no-CRC split decoding
was slower in four runs; modest overhead remains plausible.

All 105 comparisons preserved allocations/op and allocated bytes/op.
All five runs reproduced the C11 shared-library file size of 60,888 B
and C++ file sizes 544,904 B before / 545,232 B after (+328 B, +0.060%).
Hosted library file sizes are not target RAM/flash footprints.

**Accepted scope:** hosted functional, architectural and performance
acceptance for A-05, approved in PR #216. PR-head CI passed Linux/Windows,
ASan/UBSan/fuzz and Doxygen, including 178/178 C++ unit tests on Ubuntu 24.04,
C-only installed consumers and H755 cross-build. Post-merge CI is separate.
A-07 Validator CRC temporary allocations remain measurable (6 allocations,
800 B/op for the 256-byte PUS-C TC CRC16 case; paired median change +0.26%).
No physical qualification or release performance sign-off is claimed.

## v2.2 A-07.1 Validator incremental CRC acceptance (2026-12-08)

PR #218 (`d022d4016d795aa1a1e0662d0226da4d458d5798`) was squash-merged
to develop at `13bd0f77fbb7e6b894274ad26c77a82d78ebdf4e`.
All four PR workflows passed; 180/180 C++ tests on Ubuntu 26.04, C-only
consumers, ASan/UBSan/fuzz and the H755 cross-build passed. This is hosted
acceptance, not physical hardware qualification.

Five complete matched runs compared the exact pre-change baseline
`f2905c3de88768c2efe7f404498e6164cf59c6d1` against the PR head, using
Ubuntu 26.04 x86_64, GCC 15.2.0, CMake 4.5.1 and benchmark SHA-256
`b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`.

- Run 1: [Linux CI 48072380361](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48072380361), job 147498344435.
- Runs 2–5: [matched repetitions 48077072046](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48077072046), jobs 147514777469, 147514776660, 147514777718, 147514777322.
- Initial repeat workflow 48076727978 failed the checksum gate before
  measurements. The repository blob `80278cdad0cc141c371291f885c589676220398e`
  and independently computed SHA-256 matched the expected identity.
  The corrected repeat workflow checks the pinned blob and raw bytes;
  all four repetitions passed. Original discrepancy root cause is
  unverified. Failed setup jobs are not benchmark datasets.

### Validator (256-byte PUS-C TC CRC16)

| Run | Baseline ns/op | Candidate ns/op | Paired time change % |
| --- | ---: | ---: | ---: |
| 1 | 2282.42 | 2245.22 | -1.63 |
| 2 | 2307.73 | 2231.74 | -3.29 |
| 3 | 3526.46 | 3454.39 | -2.04 |
| 4 | 2307.52 | 2233.24 | -3.22 |
| 5 | 3427.84 | 3351.26 | -2.23 |

Median paired change -2.234%, mean -2.484%, sample standard deviation
0.738 percentage points. All five runs reduce allocations/op from 6 to 2
(-66.67%) and allocated bytes/op from 800 to 10 (-98.75%).
Separate secondary-header serialization for PUS coherence is retained
to preserve virtual serializer call behavior.

### Full protocol paired time statistics

Per-run percentage change is 100*(candidate_ns/baseline_ns-1); negative
is faster. Five-run median, mean and sample SD are descriptive statistics,
not WCET or proof of timing equivalence.

| Operation | Median % | Mean % | Sample SD (pp) | Min % | Max % |
| --- | ---: | ---: | ---: | ---: | ---: |
| CRC16 64 B | 0.29 | 0.40 | 0.48 | 0.01 | 1.19 |
| CRC16 1024 B | 0.02 | -0.12 | 0.31 | -0.65 | 0.09 |
| CRC16 32768 B | 0.01 | -0.03 | 0.13 | -0.25 | 0.06 |
| CUC encode | 1.42 | 0.07 | 2.87 | -4.20 | 2.60 |
| CUC decode | -0.10 | 0.35 | 1.55 | -1.32 | 2.88 |
| Manager segmentation | -1.37 | -1.02 | 1.56 | -2.67 | 1.17 |
| Manager reassembly | -5.41 | -6.70 | 4.85 | -11.98 | -0.21 |
| Manager stream load | 0.32 | 0.87 | 1.82 | -0.79 | 3.98 |
| Split CRC 64 B | 3.30 | 2.91 | 2.51 | 0.33 | 6.65 |
| Split CRC 1024 B | 0.25 | 0.41 | 1.18 | -0.67 | 2.38 |
| Split no CRC 64 B | -5.41 | -4.58 | 5.50 | -10.49 | 3.79 |
| Split no CRC 1024 B | -5.00 | -1.57 | 6.84 | -6.22 | 10.21 |
| PUS-A TC encode | 1.91 | 0.32 | 5.34 | -9.06 | 3.88 |
| PUS-A TC decode | -3.84 | -1.68 | 7.69 | -9.15 | 11.34 |
| PUS-A TM encode | 0.96 | -0.64 | 5.07 | -8.07 | 4.82 |
| PUS-A TM decode | 0.33 | 1.87 | 4.91 | -4.33 | 8.66 |
| PUS-C TC encode | 0.97 | -6.20 | 15.66 | -33.94 | 3.04 |
| PUS-C TC decode | 0.31 | -0.12 | 3.90 | -4.62 | 5.23 |
| PUS-C TM encode | -1.37 | -1.07 | 3.36 | -5.41 | 3.15 |
| PUS-C TM decode | -3.42 | -2.12 | 2.28 | -4.05 | 1.09 |
| Validator | -2.23 | -2.48 | 0.74 | -3.29 | -1.63 |

No allocation regressions in 105 paired comparisons; all 100 non-Validator
comparisons preserve allocations and allocated bytes. Largest median
slowdown +3.30% (64-byte CRC split decode); no median slowdown exceeds
the +5% analytical review reference. That scenario was slower in all
five runs and remains worth tracking, although the change does not
modify its implementation. Do not attribute unrelated timing variation
to the Validator optimization without further profiling.

All runs reproduced C11 shared-library file size 60,888 B and C++
545,232 -> 545,272 B (+40 B, +0.0073%). These are hosted file sizes.

A-07.1 is accepted and merged; post-merge CI is separate. A-07.2
redundant C11 tailoring validation remains subject to profiling.
Native Pi 5 and physical H755 release qualification remain outstanding.

## v2.2 A-07.2 PUS tailoring sizing acceptance (2026-12-08)

PR #219 head `8ce2a9cf82d7b0ea1f25f602e34e024600e10b9c` was squash-merged
at `204a0d1459f1513938abd2d6e2b9eb4285808283`. Baseline
`13bd0f77fbb7e6b894274ad26c77a82d78ebdf4e`.
[Linux CI 48078226293](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48078226293),
job 147518854002 (Ubuntu 26.04 x86_64, GCC 15.2.0, CMake 4.5.1).
Windows, Robustness and Doxygen also passed; 180/180 C++ tests and
3/3 standalone C11 suites. H755 cross-build passed, not physical execution.

Direct C11 profiling used independently built Release C-only shared
libraries, identical benchmark source from the candidate Git object,
independent fixed wire vectors, one million iterations per operation,
five paired repetitions on one runner with alternating execution order.
Absolute values are medians; percentage values are paired changes
(negative is faster), not ratios of separately aggregated medians.

| Operation | Baseline ns | Candidate ns | Median % | Mean % | Sample SD (pp) | Min % | Max % |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| PUS-A TC encode | 9.109 | 6.249 | -31.32 | -31.34 | 0.77 | -32.41 | -30.24 |
| PUS-A TC decode | 7.782 | 3.890 | -49.98 | -50.77 | 1.29 | -52.65 | -49.69 |
| PUS-A TM encode | 26.813 | 20.640 | -23.10 | -22.93 | 0.42 | -23.28 | -22.23 |
| PUS-A TM decode | 22.406 | 17.921 | -20.16 | -20.01 | 0.90 | -21.20 | -19.08 |
| PUS-C TM encode | 24.040 | 16.879 | -29.36 | -29.66 | 0.75 | -30.46 | -28.84 |
| PUS-C TM decode | 21.832 | 16.232 | -25.79 | -25.77 | 0.26 | -26.08 | -25.39 |

All 30 direct paired measurements improved. One full matched 21-scenario
protocol run used benchmark SHA-256
`b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`.

| C++ operation | Baseline ns | Candidate ns | Time change % |
| --- | ---: | ---: | ---: |
| PUS-A TC encode | 22.79 | 19.66 | -13.73 |
| PUS-A TC decode | 11.54 | 9.76 | -15.42 |
| PUS-A TM encode | 44.28 | 37.69 | -14.88 |
| PUS-A TM decode | 24.76 | 22.17 | -10.46 |
| PUS-C TM encode | 40.57 | 35.42 | -12.69 |
| PUS-C TM decode | 23.63 | 20.64 | -12.65 |

No allocation regressions across the 21 protocol scenarios; Validator
retains 2 allocations and 10 allocated bytes/op. C11 shared file size
60,888 -> 60,864 B; C++ 545,272 B unchanged. The largest unrelated
slowdown in this full run was 1024-byte no-CRC split decode (+4.00%).
Do not infer causation or target timing guarantees from those variations.
Five direct pairs on one hosted runner and one full matched run are
sufficient for this scoped optimization acceptance, not release-wide
performance sign-off or native ARM64/Cortex-M7 WCET evidence.

The private size helpers remove repeated tailoring validation only after
the public codec has checked it. Public checked sizing, field validation,
nested CUC checks, error precedence and failure-atomic output are retained.
A-07.2 accepted by the user for integration. See the architecture audit.

### Benchmark infrastructure consolidation (D-11)

The auxiliary packet parse, packet serialization and CUC path executables
share `test/performance/benchmark_measurement.h` for ordinary scalar/array
allocation interception and one-round timing. The original warmup counts
(32, 16, and 256 before the seven CUC rounds), iteration counts, CSV
columns, precision and independent operation checks remain unchanged.
CUC retains median/min and mean allocation reporting over seven rounds.
The header is test-only and included in exactly one translation unit per
executable. Allocation counts are not a comprehensive heap profiler.

The historical full-protocol benchmark is intentionally left standalone:
its pinned source SHA-256
`b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`
is used by the matched performance campaigns. Do not silently substitute
a different harness in prior results. The direct C benchmark runner was
parameterized in D-05.1; direct C benchmark source identity remains
independent of this change.

### Direct C benchmark measurement utilities (D-11)

The direct PUS, packet preflight and reassembly benchmark sources share the hosted-only
`c_benchmark_measurement.h` for the monotonic timer, failure checking and CSV
row reporting. Independent wire checks, timed operations, sinks, warmups,
iterations and CSV column/operation names remain specific to each benchmark.
Historical results remain tied to their original source bytes. The matched
runner extracts the benchmark source **and**, when required, its shared
header from the exact candidate commit, records both SHA-256 digests, and
compiles identical source bundles against the two pinned C-only libraries.
Older standalone benchmark revisions remain supported. Do not mix timings
from different harness source identities. No production target includes
this test-only header.


## v2.2 pre-freeze release-wide matched protocol campaign (2026-12-09)

**Historical checkpoint: measured, prior to #241/#243 remediation.**
[Workflow 48214025866](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48214025866),
job 147997145113; artifact `ccsdspack-release-wide-prefreeze-f8b00a74`
(ID 16242254085). Both libraries were independently built with Release flags
on one GitHub-hosted Ubuntu 26.04 x86_64 runner (GCC 15.2.0, CMake 4.5.1).
CPU affinity was pinned to logical CPU 0. For every one of five repetitions,
the candidate was bracketed by the baseline before and after, with an A/A
drift control. Each reported time delta is the **median of five paired
percentage changes** against the within-round baseline mean, not a ratio
of global means. Sample SD and raw CSV pairs are in the uploaded artifact.

- **Baseline:** released `v2.1.0` tag commit
  `92a345e71a6f85c07683126d9789973a4cf76937`.
- **Candidate:** integrated v2.2 `develop`
  `f8b00a7481c23bae9e8773ba70795514d2c4266a`.
- **Benchmark:** identical historical `test/performance/protocol_benchmark.cpp`,
  SHA-256 `b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`.
  It remains deliberately unmodified despite D-11 benchmark utilities.
- **Scope:** 21 public C++ protocol scenarios, measured operator-new allocation
  counts/bytes, C11/C++ DSO byte footprints. Not a C11 zero-allocation formal
  proof, MCU WCET, native ARM64 run, or source-freeze qualification.

| Operation | Variant | Median paired time change | Sample SD (pp) | Allocations baseline → candidate |
| --- | --- | ---: | ---: | ---: |
| Split decode | no CRC, 64 B | **+12.98%** | 2.98 | 5 → 5 |
| Split decode | no CRC, 1024 B | **+6.70%** | 2.71 | 5 → 5 |
| Split decode | CRC16, 64 B | +2.84% | 3.88 | 7 → 5 |
| Split decode | CRC16, 1024 B | −0.31% | 2.76 | 7 → 5 |
| Manager segmentation | 4096 → 256 B packets | +5.73% | 2.96 | 148 → 148 |
| Manager stream load | 4096 B | +2.69% | 2.04 | 396 → 396 |
| Manager reassembly | 4096 B | −4.45% | **31.90** | 1 → 1 |
| Validator | PUS-C TC / CRC16 / 256 B | −2.73% | 1.35 | **6 → 2** |
| PUS-A TC | encode / decode | −11.64% / −13.28% | 3.30 / 7.06 | 1 → 1 / 0 → 0 |
| PUS-A TM | encode / decode | −9.23% / −18.29% | 9.60 / 10.31 | 1 → 1 / 0 → 0 |
| PUS-C TC | encode / decode | +0.64% / +0.15% | 1.89 / 3.13 | 1 → 1 / 0 → 0 |
| PUS-C TM | encode / decode | +0.52% / −1.92% | 2.75 / 23.72 | 1 → 1 / 0 → 0 |
| CUC | encode / decode | +1.49% / +1.73% | 4.19 / 3.76 | 1 → 1 / 0 → 0 |
| Isolated CRC16 | 64 / 1024 / 32768 B | −1.91% / −1.09% / +0.20% | 1.58 / 0.82 / 2.04 | 0 → 0 |

All 21 scenarios completed and **none increased the instrumented allocations
or allocated bytes per operation**. Validator allocated bytes fell 800 → 10.
CRC16 split decoding fell 452 → 376 B at 64 B and 4292 → 3256 B at 1024 B.
The CPU-pinned A/A controls still exhibited noise (up to 53.01% for PUS-A
TM decode), and Manager reassembly displayed high variance. Avoid claiming
uniform timing wins or definitive reassembly speedup.

Same-build-toolchain shared-file sizes: C11 DSO **56,280 → 60,840 B**
(+4,560 B), C++ DSO **546,536 → 545,576 B** (−960 B).
These are host DSO byte counts, **not** link-time Cortex-M7 retained
text/data/bss or RAM usage; that target evidence is outstanding.

### Direct C11 matched companion campaign

[Workflow 48215068897](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48215068897),
artifact `ccsdspack-release-wide-direct-c-f8b00a74`
(ID 16243090671), passed **14/14** additional measured direct-C scenarios.
The same released v2.1.0 and integrated v2.2 source commits were
independently built as C-only Release shared libraries with GCC 15.2.0
on Ubuntu 26.04, using three **identical candidate-source benchmark files**
compiled against both libraries. Each source and the shared measurement
header has a pinned SHA-256 in the artifact's metadata. The PUS, packet
and reassembly benchmark-source hashes are respectively:

- `86a3333fc6ddb9c737e265ea993d69f9d5ebd4b67f6776517465fa940acaa4f4`;
- `b28a0d9b185fb290c91023a4f64a4b362d7b4fe9029c970ed7571dfd5e861ca8`;
- `37893bc2ddc5e23861581b52b822fd139de39ad57ec6b68b967af757c96e0c20`.

Shared measurement header SHA-256:
`5750a1b8ace10d3215a197cf43686154c1f3e1d4f35277dab2f6c29f8e0acd5f`.
This separate direct-C harness alternates baseline/candidate execution order
over five pairs; unlike the C++ campaign above, **it does not pin one CPU**.
Percentages are medians of the five paired changes. No C11 allocation
counting is performed in this suite; C11 no-heap properties require
independent API/build inspection and tests, not timing inference.

| Direct C11 operation | Median paired time change | Sample SD (pp) |
| --- | ---: | ---: |
| PUS-A TC encode / decode | **−40.12% / −46.10%** | 3.39 / 7.50 |
| PUS-A TM encode / decode | +2.50% / −4.54% | 0.32 / 2.17 |
| PUS-C TM encode / decode | −4.10% / −9.44% | 3.69 / 2.47 |
| Packet preflight finalize, no CRC / CRC16 | −7.46% / −3.47% | 1.50 / 0.53 |
| Packet preflight encode, no CRC / CRC16 | +1.19% / −2.23% | **10.55 / 10.99** |
| Reassembly checked, 1 / 256 | **−14.51% / −14.72%** | 2.40 / 3.99 |
| Reassembly unchecked, 1 / 256 | +3.73% / +3.69% | **13.69 / 11.12** |

The 14 direct-C results reinforce that several consolidated operations
improved, but noisy unchecked reassembly and packet-encode measurements do
not justify stable regression/improvement claims. The C++ no-CRC split
decode cost remains a separately measured release-performance exception
requiring disposition under [issue #240](https://github.com/ExoSpaceLabs/CCSDSPack/issues/240).
Neither hosted suite measures actual Cortex-M7 runtime or WCET.

### Historical performance gate before #241/#243 remediation

The no-CRC split-buffer slowdown is **consistent with the tradeoff already
measured and recorded in issue #182 / PR #184**, when the single C11
contiguous/split authority eliminated an aggregate CRC-input temporary:
the prior same-runner 64-B no-CRC path grew from 154.39 to 168.15 ns and
the 1024-B path from 208.73 to 230.09 ns, while CRC16 split allocation
count fell 7 → 5. The current cross-release campaign is not sufficient
to attribute all time changes solely to #184, but the slowdown is known
rather than newly introduced by the D-11 test-only integration.

**Not accepted merely because CI is green:** review/accept this bounded
performance tradeoff explicitly or implement and independently remeasure
a safe C11/C++ alternative preserving wire rules, diagnostic order,
transactionality, C-only/MCU operation and allocation gains. If revised,
repeat the exact-source combined CI and matched campaign. Pre-freeze
performance evidence must not be presented as native Pi 5/physical H755
qualification or an approved v2.2 release.


## v2.2 integrated split and segmentation remediation (2026-12-09)

**Implementation:** [#241](https://github.com/ExoSpaceLabs/CCSDSPack/pull/241)
merged at `0e5041f43078eb49ff0392735ceb5f2dd7bb4e61`;
[#243](https://github.com/ExoSpaceLabs/CCSDSPack/pull/243) merged at
`3ef635213f2bd1f316297da137947b0a8d1c5d47`.
Both preserve C11 validation/segmentation authority and public APIs. Split
parsing stages its owning DataField directly from the checked borrowed
span; Manager copies each C11-planned nonempty segment directly into the
owning Packet. No input span survives the operation. Independent literal
wire, input-lifetime, CRC-only, modulo-rollover and failure-preservation
tests cover these changes. C11 sources are unchanged by these two PRs.

**Matched evidence:** [run 48263882665](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48263882665),
job 148164264787, successful. Artifacts:
`ccsdspack-release-wide-prefreeze-3ef63521` (16264141748) and
`ccsdspack-release-wide-direct-c-3ef63521` (16264286570).
Released baseline `92a345e71a6f85c07683126d9789973a4cf76937`,
combined implementation `3ef635213f2bd1f316297da137947b0a8d1c5d47`,
pre-fix integrated baseline `f8b00a7481c23bae9e8773ba70795514d2c4266a`.
Same immutable historical protocol benchmark SHA-256
`b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`;
Ubuntu 26.04, GCC 15.2.0, CMake 4.5.1, x86_64, CPU0, five
baseline/candidate/baseline repetitions per comparison. The harness asserts
allocation counts and bytes are invariant across all five pairs for each
scenario. Negative time deltas mean lower latency.

| Operation | Variant | Median vs v2.1.0 | SD (pp) | Max abs A/A drift (%) | Median vs pre-fix develop | Allocations/op vs v2.1.0 | Allocated bytes/op vs v2.1.0 |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| crc16 | 1024_bytes | −0.05% | 0.42 | 0.49 | −0.11% | 0 → 0 | 0 → 0 |
| crc16 | 32768_bytes | −0.06% | 0.21 | 0.13 | +0.05% | 0 → 0 | 0 → 0 |
| crc16 | 64_bytes | −0.08% | 0.20 | 0.91 | +0.00% | 0 → 0 | 0 → 0 |
| cuc_decode | explicit_4_2 | +1.78% | 0.32 | 0.61 | −0.66% | 0 → 0 | 0 → 0 |
| cuc_encode | explicit_4_2 | −3.19% | 1.16 | 1.98 | −0.07% | 1 → 1 | 7 → 7 |
| manager_reassembly | 4096_from_256 | +0.95% | 1.79 | 2.35 | +2.15% | 1 → 1 | 4096 → 4096 |
| manager_segment | 4096_to_256 | +4.23% | 1.25 | 2.73 | −8.78% | 148 → 130 | 22792 → 18696 |
| manager_stream_load | 4096_from_256 | +3.43% | 0.46 | 1.37 | +0.19% | 396 → 396 | 56279 → 56279 |
| packet_split_decode | crc16_1024 | −1.18% | 2.57 | 4.30 | −0.63% | 7 → 3 | 4292 → 1208 |
| packet_split_decode | crc16_64 | −4.39% | 1.32 | 1.94 | −3.12% | 7 → 3 | 452 → 248 |
| packet_split_decode | none_1024 | −17.11% | 4.68 | 13.86 | −24.39% | 5 → 3 | 3256 → 1208 |
| packet_split_decode | none_64 | −7.19% | 4.46 | 12.09 | −15.05% | 5 → 3 | 376 → 248 |
| pus_decode | pus_a_tc | −15.44% | 3.03 | 4.79 | +3.04% | 0 → 0 | 0 → 0 |
| pus_decode | pus_a_tm_timestamp | −17.80% | 0.69 | 1.85 | +0.08% | 0 → 0 | 0 → 0 |
| pus_decode | pus_c_tc | −0.14% | 2.25 | 3.63 | +0.79% | 0 → 0 | 0 → 0 |
| pus_decode | pus_c_tm_timestamp | −18.04% | 1.37 | 4.46 | −0.02% | 0 → 0 | 0 → 0 |
| pus_encode | pus_a_tc | −14.00% | 0.68 | 1.35 | +0.18% | 1 → 1 | 5 → 5 |
| pus_encode | pus_a_tm_timestamp | −7.75% | 0.75 | 1.52 | −0.08% | 1 → 1 | 13 → 13 |
| pus_encode | pus_c_tc | +0.00% | 1.14 | 1.29 | +0.55% | 1 → 1 | 5 → 5 |
| pus_encode | pus_c_tm_timestamp | −6.82% | 1.12 | 1.88 | −0.41% | 1 → 1 | 14 → 14 |
| validator | pus_c_tc_crc16_256 | −3.23% | 0.46 | 0.70 | +0.52% | 6 → 2 | 800 → 10 |

All 21 scenarios ran in both comparisons with no measured allocation
regressions. Split no-CRC regression is recovered in the integrated run:
64/1024 B −7.19%/−17.11% vs release and −15.05%/−24.39% vs pre-fix
develop. The candidate-only run 48259067530 showed larger improvements;
the integrated numbers above govern this checkpoint. The 64-B release
comparison has appreciable A/A drift, but both comparisons reduce
allocations and the pre-fix comparison confirms the direction.

Manager segmentation reduced 148→130 allocations and 22,792→18,696
allocated bytes/op (−4,096 B). The isolated #243 campaign 48259759532
measured −0.97% vs release and −8.85% vs its baseline; the combined
campaign instead reports **+4.23% vs release**, −8.78% vs pre-fix develop
(with 31.02% max A/A drift in the latter). Do not claim release-wide
timing parity. The allocation improvement is repeatable; the residual
release latency requires explicit acceptance or further targeted review
under #242. Stream load +3.43% and CUC decode +1.78% are also retained
as measured, not rounded into a blanket timing pass.

C++ hosted DSO size: 546,536 B (release), 545,576 B (pre-fix),
545,368 B (combined). C11 DSO 56,280→60,840 B versus release, identical
size and SHA-256 to pre-fix (`11a9beaee5b064da2aa5231fb24a1c2f239c1734923c1e036e93c3d994b418e5`).
These are host shared-file sizes, not target flash/RAM usage.

### Direct C11 companion on combined implementation

All 14 direct-C scenarios passed the benchmark checks in the same workflow.
The direct harness alternates baseline/candidate order but is not CPU-pinned
and does not instrument allocation. The release comparison gives:

| Operation | Median paired change | SD (pp) |
| --- | ---: | ---: |
| PUS-A TC encode / decode | −32.20% / −41.66% | 1.24 / 2.05 |
| PUS-A TM encode / decode | +3.22% / −5.74% | 11.10 / 1.34 |
| PUS-C TM encode / decode | −6.95% / −8.18% | 0.79 / 1.83 |
| Packet finalize none / CRC16 | −9.57% / −0.15% | 0.44 / 0.89 |
| Packet encode none / CRC16 | −3.50% / −1.07% | 7.11 / 1.22 |
| Reassembly checked 1 / 256 | −9.60% / −9.61% | 0.48 / 1.20 |
| Reassembly unchecked 1 / 256 | **+8.49% / +8.14%** | 0.25 / 1.17 |

Unchecked C reassembly absolute median time increased from 15.534 to
16.844 ns (1-byte case) and 14.960 to 16.179 ns (256-byte case).
The prior direct campaign was noisy, so this stable result merits a
specific timing disposition, not a correctness claim. The two C++
optimizations cannot account for changes in the identical pre-fix C11
binary. Checked reassembly retains the improvement.

**Gate status:** pre-freeze hosted evidence, not release acceptance.
#240's targeted split regression is recovered; #242's residual
segmentation latency and direct unchecked reassembly timing require
explicit disposition under #222. Maintain all validation, ownership,
transactionality and compatibility contracts. Hosted CI and documentation
are the current priority; native Pi 5 and physical H755 runs are deferred
until a separately authorized exact implementation freeze. No version
increment, main promotion, tag, publication or hardware execution.


## v2.2 repeated hosted performance disposition (2026-12-09)

The documentation-only PR #244 was merged at
`fc2f535559bb54aa61b3328f426f71bcaa1b3680`. Its diff against the prior
qualified implementation `3ef635213f2bd1f316297da137947b0a8d1c5d47`
contains nine Markdown files only. The repeated workflow explicitly
checked source identity and absence of changes to src/inc/test/build
entrypoints and workflows. **No production change**.

[Repeat workflow 48294046742](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48294046742)
on audit harness `97efe21bcf3413978600d7d19f67ee6e1ebb5214`:
three independently scheduled Ubuntu 26.04 jobs, all successful
(148268654239, 148268654913, 148268654676, in campaign order).
Two jobs reported the same Azure hostname, the third an AWS hostname;
at least two observed host environments, not three independently verified
physical machines. Each job independently builds the exact release and
candidate for five pairs. The C++ benchmark uses CPU0 and baseline /
candidate / baseline brackets; the direct-C harness alternates order
and remains unpinned. The historical benchmark hash and baseline SHAs
are unchanged from the preceding section. All raw CSV pairs and metadata
are retained in six artifacts:

| Campaign | C++ release and incremental artifact ID | Direct C artifact ID |
| --- | ---: | ---: |
| 1 | 16277708561 | 16277403709 |
| 2 | 16278899093 | 16279378842 |
| 3 | 16279853736 | 16277263811 |

Each campaign measures 21 C++ scenarios against release and pre-fix
develop, and 14 direct-C scenarios against release: **840 paired scenario
observations** (315 C++ release, 315 C++ incremental, 210 direct C).
The pooled median is the median of the 15 individual paired changes,
not the mean of campaign medians. Equal job sizes weight the jobs equally;
the two same-host jobs mean this is not a population-wide statistical
inference. Prior campaign 48263882665 remains separate historical
evidence and is not included in the pooled median. A/A drift is the
maximum absolute baseline-before/after percent difference across all
15 C++ pairs. No arbitrary timing CI threshold was introduced.

### C++ results (15 pairs per scenario and baseline)

| Operation | Variant | Run 1 median | Run 2 median | Run 3 median | Pooled vs release | Pair range vs release | Max A/A drift (%) | Pooled vs pre-fix | Allocations/op vs release | Bytes/op vs release |
| --- | --- | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| crc16 | 1024_bytes | +0.02% | +0.03% | +0.37% | +0.09% | −0.14% to +0.49% | 0.40 | −0.03% | 0 → 0 | 0 → 0 |
| crc16 | 32768_bytes | −0.01% | +0.03% | −0.27% | −0.02% | −0.28% to +0.16% | 0.37 | −0.00% | 0 → 0 | 0 → 0 |
| crc16 | 64_bytes | −0.13% | +0.05% | −0.42% | −0.12% | −0.60% to +0.46% | 0.95 | −0.06% | 0 → 0 | 0 → 0 |
| cuc_decode | explicit_4_2 | +3.91% | +4.16% | +2.52% | +3.91% | +1.43% to +4.56% | 2.59 | −0.29% | 0 → 0 | 0 → 0 |
| cuc_encode | explicit_4_2 | −1.93% | −2.76% | −3.45% | −2.76% | −4.35% to +0.45% | 8.65 | +0.38% | 1 → 1 | 7 → 7 |
| manager_reassembly | 4096_from_256 | −11.88% | −10.49% | +8.11% | −9.41% | −17.09% to +13.11% | 6.30 | +0.36% | 1 → 1 | 4096 → 4096 |
| manager_segment | 4096_to_256 | −3.65% | −1.23% | −4.06% | −2.10% | −5.07% to +1.11% | 3.48 | −9.06% | 148 → 130 | 22792 → 18696 |
| manager_stream_load | 4096_from_256 | +2.30% | +2.26% | +2.65% | +2.40% | +1.51% to +3.08% | 1.34 | −0.28% | 396 → 396 | 56279 → 56279 |
| packet_split_decode | crc16_1024 | −1.15% | −0.96% | −0.50% | −0.96% | −1.36% to −0.23% | 0.85 | −0.71% | 7 → 3 | 4292 → 1208 |
| packet_split_decode | crc16_64 | −6.23% | −6.33% | −4.78% | −6.12% | −6.56% to −4.52% | 1.00 | −6.71% | 7 → 3 | 452 → 248 |
| packet_split_decode | none_1024 | −20.93% | −20.48% | −18.82% | −20.53% | −30.35% to −13.66% | 15.85 | −28.71% | 5 → 3 | 3256 → 1208 |
| packet_split_decode | none_64 | −21.47% | −23.11% | −13.28% | −21.47% | −24.83% to −5.06% | 4.45 | −22.25% | 5 → 3 | 376 → 248 |
| pus_decode | pus_a_tc | −27.53% | −28.12% | −6.89% | −25.98% | −29.59% to −0.45% | 11.43 | +0.05% | 0 → 0 | 0 → 0 |
| pus_decode | pus_a_tm_timestamp | −16.05% | −15.91% | −11.17% | −15.21% | −18.04% to −10.21% | 7.06 | +0.16% | 0 → 0 | 0 → 0 |
| pus_decode | pus_c_tc | −0.41% | +0.31% | −0.94% | −0.82% | −6.61% to +0.84% | 8.04 | −1.23% | 0 → 0 | 0 → 0 |
| pus_decode | pus_c_tm_timestamp | −17.65% | −16.83% | −15.90% | −16.71% | −23.17% to −14.08% | 12.87 | −0.52% | 0 → 0 | 0 → 0 |
| pus_encode | pus_a_tc | −16.67% | −16.75% | −11.64% | −16.17% | −18.15% to +36.09% | 3.48 | −0.98% | 1 → 1 | 5 → 5 |
| pus_encode | pus_a_tm_timestamp | −3.32% | −3.93% | +1.34% | −2.99% | −5.97% to +11.66% | 3.48 | −0.57% | 1 → 1 | 13 → 13 |
| pus_encode | pus_c_tc | −0.04% | +1.89% | −0.24% | +0.07% | −2.63% to +5.34% | 4.88 | −0.05% | 1 → 1 | 5 → 5 |
| pus_encode | pus_c_tm_timestamp | −4.83% | −3.49% | −3.13% | −3.52% | −7.89% to −0.89% | 10.85 | −0.95% | 1 → 1 | 14 → 14 |
| validator | pus_c_tc_crc16_256 | −1.68% | −1.73% | −1.02% | −1.21% | −2.21% to +0.30% | 1.71 | +0.19% | 6 → 2 | 800 → 10 |

All allocations and bytes are invariant within each five-pair run and
consistent across the three jobs; no measured allocation regression.
The split regression is recovered (#240): every no-CRC pair improved
against release at both sizes, as did each of the four split campaign
medians. Manager segmentation (#242) has three negative campaign medians
against release and all 15 incremental pairs improve; the previous
+4.23% release median was not reproduced in the repeat campaigns.
Allocation improvements remain 148→130 and 22,792→18,696 B/op.

### Direct C results (15 alternating pairs per scenario)

| Operation | Run 1 median | Run 2 median | Run 3 median | Pooled vs release | Pair range | Candidate minus baseline median ns (runs 1/2/3) |
| --- | ---: | ---: | ---: | ---: | --- | --- |
| pus_a_tc_encode | −40.16% | −40.27% | −32.74% | −39.86% | −45.25% to −29.51% | −5.176 / −5.208 / −3.041 |
| pus_a_tc_decode | −46.27% | −46.24% | −51.70% | −46.36% | −55.97% to −24.00% | −5.182 / −5.194 / −4.190 |
| pus_a_tm_encode | +3.33% | +2.95% | +5.78% | +3.33% | −0.58% to +8.38% | +0.920 / +0.749 / +1.254 |
| pus_a_tm_decode | −1.25% | −6.59% | −3.32% | −3.32% | −8.41% to +24.41% | −0.793 / −0.882 / −0.743 |
| pus_c_tm_encode | −1.96% | −6.38% | −1.86% | −2.80% | −17.99% to +0.81% | −0.419 / −1.685 / −0.370 |
| pus_c_tm_decode | −8.79% | −12.85% | −12.88% | −12.85% | −26.79% to +0.47% | −3.164 / −2.228 / −2.742 |
| finalize_none | −7.48% | −7.11% | −9.21% | −7.51% | −19.42% to −3.15% | −0.629 / −0.834 / −0.782 |
| finalize_crc16 | −3.23% | −4.09% | −3.10% | −3.48% | −4.54% to −1.53% | −2.141 / −2.722 / −1.830 |
| encode_none | −17.26% | −12.62% | −1.27% | −10.94% | −27.41% to +1.76% | −3.376 / −2.468 / −0.203 |
| encode_crc16 | −18.62% | −13.59% | −3.70% | −13.46% | −26.98% to −1.21% | −3.095 / −2.744 / −0.541 |
| reassembly_checked_1 | −14.39% | −14.70% | −7.36% | −12.12% | −19.51% to −6.23% | −4.514 / −4.630 / −1.363 |
| reassembly_checked_256 | −11.96% | −14.67% | −7.40% | −11.75% | −21.72% to −7.17% | −4.402 / −4.638 / −1.398 |
| reassembly_unchecked_1 | +4.02% | +3.86% | +11.71% | +4.13% | −3.39% to +15.52% | +0.563 / +0.557 / +1.091 |
| reassembly_unchecked_256 | +4.14% | +3.83% | +12.02% | +10.73% | +3.44% to +15.51% | +0.554 / +0.537 / +1.161 |

### Scoped pre-freeze engineering disposition

- **#240: recovered.** Retain #241 and its independent ownership,
  CRC-only and transactional tests. No additional split optimization
  required for the hosted gate.
- **#242: recovered at campaign-median level.** Retain #243: repeat
  segmentation pooled median −2.10% vs release and −9.06% vs pre-fix,
  repeatable allocation/byte gains. A prior +4.23% median and individual
  positive pairs remain recorded; no guaranteed latency improvement is
  claimed on every execution.
- **Unchecked C11 reassembly: accept bounded hosted tradeoff.** The
  1/256-byte pooled medians are +4.13%/+10.73%; individual campaign
  differences of median latency are approximately +0.54 to +1.16 ns.
  Prior +1.31/+1.22 ns results support a small real cost. Checked mode
  instead improves in every campaign (pooled −12.12%/−11.75%).
  Unchecked means sequence-continuity checking disabled, **not**
  unchecked pointer, header or capacity validation. Source review of
  `src/c/reassembly.c` and `src/c/primary_header.c` confirms the
  shared checked header validation and transactional copy remain, and
  the diagnostic-aware header validator is one plausible cost source
  (no causal microbenchmark or instruction-level proof). Do not
  duplicate wire rules, remove bounds checks, or revert D-05 to save
  this hosted nanosecond-scale cost. No new public unchecked API.
- **Other residuals:** CUC decode +3.91%, stream load +2.40%, direct
  PUS-A TM encode +3.33% pooled; accept as small hosted costs with no
  demonstrated functional or allocation regression. Manager reassembly
  is heterogeneous (campaign medians −11.88/−10.49/+8.11% vs release);
  do not infer a universal speedup or a reproducible cross-host regression.
  Retain its safety/transactionality improvements and flag it for target
  characterization. PUS-C TC enc/dec and isolated CRC effectively near
  baseline. A single positive outlier does not justify unsafe refactoring.
- **Scope:** this is a pre-freeze engineering disposition of the measured
  hosted costs, not proof of target timing budgets, WCET, determinism on
  real hardware, or new standards compliance. No user-specified hard
  timing budget was available. Reopen if the later exact-source target
  evidence violates a mission budget or reveals a reproducible material
  cost. Preserve all independent fixed/negative tests and existing
  validation/ownership contracts. No version increment, freeze, main
  promotion, tagging, publication or device execution.
