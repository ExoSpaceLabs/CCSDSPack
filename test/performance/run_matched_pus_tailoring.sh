#!/usr/bin/env bash
# Copyright 2025-2026 ExoSpaceLabs
# SPDX-License-Identifier: Apache-2.0
# Run identical direct C benchmark against two independently built C-only
# shared libraries; alternate execution order across five paired repetitions.
set -euo pipefail
if [[ $# != 3 && $# != 5 ]]; then
  echo "usage: $0 baseline-sha candidate-sha output-dir [benchmark-source operation-count]" >&2
  exit 2
fi
benchmark_source="${4:-test/performance/pus_tailoring_benchmark.c}"
operation_count="${5:-6}"
[[ "$operation_count" =~ ^[1-9][0-9]*$ ]] || exit 2
root="$(git rev-parse --show-toplevel)"
out="$(realpath -m "$3")"
mkdir -p "$out"
tmp="$(mktemp -d)"
cleanup() {
  for label in baseline candidate; do
    git -C "$root" worktree remove --force "$tmp/$label" >/dev/null 2>&1 || true
  done
  rm -rf "$tmp"
}
trap cleanup EXIT
for ref in "$1" "$2"; do
  git -C "$root" cat-file -e "$ref^{commit}" 2>/dev/null || git -C "$root" fetch --no-tags --depth=1 origin "$ref"
done
baseline="$(git -C "$root" rev-parse "$1^{commit}")"
candidate="$(git -C "$root" rev-parse "$2^{commit}")"
# Read benchmark source from the exact candidate object, not PR merge ref.
git -C "$root" show "$candidate:$benchmark_source" > "$tmp/benchmark.c"
benchmark_header="test/performance/c_benchmark_measurement.h"
if grep -Fq '#include "c_benchmark_measurement.h"' "$tmp/benchmark.c"; then
  git -C "$root" show "$candidate:$benchmark_header" > "$tmp/c_benchmark_measurement.h"
fi
{
  echo "benchmark_source=$benchmark_source"
  echo "baseline_sha=$baseline"
  echo "candidate_sha=$candidate"
  echo "benchmark_sha256=$(sha256sum "$tmp/benchmark.c" | cut -d' ' -f1)"
  if [[ -f "$tmp/c_benchmark_measurement.h" ]]; then
    echo "benchmark_header=$benchmark_header"
    echo "benchmark_header_sha256=$(sha256sum "$tmp/c_benchmark_measurement.h" | cut -d' ' -f1)"
  fi
  echo "compiler=$(gcc -dumpfullversion)"
  cmake --version
  uname -a
  lscpu
} > "$out/metadata.txt"
for label in baseline candidate; do
  ref="$baseline"
  [[ "$label" != candidate ]] || ref="$candidate"
  git -C "$root" worktree add --detach "$tmp/$label" "$ref"
  cmake -S "$tmp/$label" -B "$tmp/$label/build" -DCMAKE_BUILD_TYPE=Release -DCCSDSPACK_BUILD_CPP=OFF -DCCSDSPACK_BUILD_C_TESTS=OFF
  cmake --build "$tmp/$label/build" --parallel 2
  gcc -O3 -std=c11 -Wall -Wextra -Werror -I"$tmp/$label/inc" "$tmp/benchmark.c" \
      -L"$tmp/$label/build/lib" -Wl,-rpath,"$tmp/$label/build/lib" -lccsdspack_c -o "$tmp/$label/benchmark"
done
for rep in 1 2 3 4 5; do
  if (( rep % 2 )); then order=(baseline candidate); else order=(candidate baseline); fi
  for label in "${order[@]}"; do
    "$tmp/$label/benchmark" "$label" | tee "$out/$label-$rep.csv"
    test "$(wc -l < "$out/$label-$rep.csv")" -eq "$((operation_count + 1))"
  done
done
python3 - "$out" "$operation_count" <<'PY'
import csv, pathlib, statistics, sys
out = pathlib.Path(sys.argv[1])
pairs = {}
for rep in range(1, 6):
    rows = {}
    for label in ("baseline", "candidate"):
        with (out / f"{label}-{rep}.csv").open() as f:
            rows[label] = {r["operation"]: float(r["ns_per_op"]) for r in csv.DictReader(f)}
    assert len(rows["baseline"]) == len(rows["candidate"]) == int(sys.argv[2])
    assert rows["baseline"].keys() == rows["candidate"].keys()
    for op, b in rows["baseline"].items():
        c = rows["candidate"][op]
        assert b > 0 and c > 0
        pairs.setdefault(op, []).append((b, c))
with (out / "comparison.csv").open("w") as f:
    w = csv.writer(f)
    w.writerow(["operation", "baseline_median_ns", "candidate_median_ns", "median_paired_percent", "mean_paired_percent", "sample_sd_pp", "min_percent", "max_percent"])
    for op, p in pairs.items():
        d = [100 * (c/b-1) for b,c in p]
        w.writerow([op, statistics.median(b for b,c in p), statistics.median(c for b,c in p),
                    statistics.median(d), statistics.mean(d), statistics.stdev(d), min(d), max(d)])
print((out / "comparison.csv").read_text(), end="")
print("CCSDSPACK_MATCHED_C_CODEC_BENCHMARK:PASS")
if int(sys.argv[2]) == 6:
    print("CCSDSPACK_MATCHED_PUS_TAILORING_BENCHMARK:PASS")
PY
