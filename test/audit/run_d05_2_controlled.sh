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
{
  echo "benchmark_source=$benchmark_source"
  echo "baseline_sha=$baseline"
  echo "candidate_sha=$candidate"
  echo "benchmark_sha256=$(sha256sum "$tmp/benchmark.c" | cut -d' ' -f1)"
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
cpu="$(python3 -c 'import os; print(min(os.sched_getaffinity(0)))')"
echo "pinned_cpu=$cpu" >> "$out/metadata.txt"
for label in baseline candidate; do
  lib="$tmp/$label/build/lib/libccsdspack_c.so"
  objdump -d --no-show-raw-insn --disassemble=ccsds_reassembly_accept "$lib" > "$out/$label-reassembly.asm"
  sha256sum "$lib" > "$out/$label-library.sha256"
done
for rep in 1 2 3 4 5; do
  for label in baseline candidate after; do
    executable="$label"
    [[ "$label" != after ]] || executable=baseline
    taskset -c "$cpu" "$tmp/$executable/benchmark" "$label" | tee "$out/$label-$rep.csv"
    test "$(wc -l < "$out/$label-$rep.csv")" -eq "$((operation_count + 1))"
  done
done
python3 - "$out" "$operation_count" <<'PY'
import csv, pathlib, statistics, sys, json
out = pathlib.Path(sys.argv[1])
pairs = {}
for rep in range(1, 6):
    rows = {}
    for label in ("baseline", "candidate", "after"):
        with (out / f"{label}-{rep}.csv").open() as f:
            rows[label] = {r["operation"]: float(r["ns_per_op"]) for r in csv.DictReader(f)}
    assert all(len(r) == int(sys.argv[2]) for r in rows.values())
    assert rows["baseline"].keys() == rows["candidate"].keys() == rows["after"].keys()
    for op, b in rows["baseline"].items():
        c, a = rows["candidate"][op], rows["after"][op]
        assert min(b,c,a) > 0
        pairs.setdefault(op, []).append((b,c,a))
summary = []
for op, p in pairs.items():
    d = [100*(c/((b+a)/2)-1) for b,c,a in p]
    aa = [100*(a/b-1) for b,c,a in p]
    row = dict(operation=op, median_percent=statistics.median(d),
               runs=d, aa_median=statistics.median(aa), aa_runs=aa)
    summary.append(row)
    print("D05_CONTROLLED",json.dumps(row))
(out / "summary.json").write_text(json.dumps(summary,indent=2))
print("CCSDSPACK_D05_CONTROLLED:PASS")
PY
cat "$out/metadata.txt"
