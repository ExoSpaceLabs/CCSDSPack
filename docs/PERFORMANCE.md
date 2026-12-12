# CCSDSPack performance evidence

The current hosted disposition is recorded below. [Complete historical benchmark record](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/PERFORMANCE.md) preserves every earlier campaign, harness description, source identity and measurement table. Qualification gates are tracked in the [roadmap](V2_2_ROADMAP.md).

## Reproducing matched qualification

Routine Linux CI builds and runs current-version benchmarks. Release qualification uses explicit source identities and repeated matched measurements instead of branch-specific CI steps.

On a clean Linux qualification checkout, set `BASELINE_SHA` to the full approved comparison commit and `CANDIDATE_SHA` to the full checkout commit. The C++ runner preserves the established 21-scenario benchmark source hash and five CPU-pinned baseline/candidate/baseline comparisons; the three direct C11 runners cover 14 scenarios with five paired measurements each.

```bash
test "$(git rev-parse HEAD)" = "$CANDIDATE_SHA" || exit 1
python3 test/performance/release_wide_perf.py . build/matched-cpp \
  "$BASELINE_SHA" "$CANDIDATE_SHA"
bash test/performance/run_matched_pus_tailoring.sh \
  "$BASELINE_SHA" "$CANDIDATE_SHA" "$PWD/build/matched-c-pus"
bash test/performance/run_matched_pus_tailoring.sh \
  "$BASELINE_SHA" "$CANDIDATE_SHA" "$PWD/build/matched-c-packet" \
  test/performance/packet_preflight_benchmark.c 4
bash test/performance/run_matched_pus_tailoring.sh \
  "$BASELINE_SHA" "$CANDIDATE_SHA" "$PWD/build/matched-c-reassembly" \
  test/performance/reassembly_preflight_benchmark.c 4
```

Repeat on three independently scheduled runner jobs for the release-wide campaign; retain raw CSV, metadata and source identities. Review any benchmark-source change explicitly before using it as a new matched baseline. Timing dispositions require engineering review, not an unconditional pass threshold.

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
and remains unpinned. The comparison baseline is released v2.1.0 `92a345e71a6f85c07683126d9789973a4cf76937`; the incremental baseline is `f8b00a7481c23bae9e8773ba70795514d2c4266a`. Historical benchmark SHA-256: `b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5`. All raw CSV pairs and metadata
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

## Replacement candidate reconciliation (2026-12-12)

The original frozen revision `de569e066622ef65d3caf38199c5ebb38f124b9e` completed [exact-source qualification run 48544313711](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48544313711). Its repeated hosted disposition and raw artifact identities are preserved in [#251](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251). The later #255 correction changed hosted runtime paths and validation tooling, not src/inc or benchmark sources. The replacement candidate `58826e2b8e750e238eb77dfd33536551a2d8d762` passed both physical functional campaigns, including a C11 DSO hash identical to the preceding Pi build, and the MCU archive matching the preceding hosted cross-build. These are not timing measurements. A final matched rerun using the same two baselines, benchmark sources and three campaigns is underway in [run 49004025665](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/49004025665); results require review before release acceptance. No target WCET or mission-specific timing budget is asserted.
