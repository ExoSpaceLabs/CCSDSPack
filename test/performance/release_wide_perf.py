#!/usr/bin/env python3
"""Pre-freeze release-wide C++ performance comparison; no source mutation."""
import csv
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

repo = Path(sys.argv[1]).resolve()
out = Path(sys.argv[2]).resolve()
baseline, candidate = sys.argv[3:]
out.mkdir(parents=True, exist_ok=True)
source = repo / "test/performance/protocol_benchmark.cpp"
assert source.is_file()
assert hashlib.sha256(source.read_bytes()).hexdigest() == "b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5", "historical benchmark source changed"
def run(cmd, **kwargs):
    return subprocess.check_output(cmd, text=True, **kwargs)
def call(cmd):
    subprocess.check_call(cmd)
def head(ref):
    return run(["git", "-C", str(repo), "rev-parse", ref + "^{commit}"]).strip()
assert head("HEAD") == candidate, "candidate source must be pinned checkout"
assert head(baseline) == baseline and head(candidate) == candidate
cpu = min(os.sched_getaffinity(0))
metadata = {
    "purpose": "source-pinned pre-freeze matched protocol performance comparison",
    "baseline_sha": baseline, "candidate_sha": candidate,
    "benchmark_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
    "host": run(["uname", "-a"]).strip(), "cpu_affinity": cpu,
    "compiler": run(["g++", "--version"]).splitlines()[0],
    "cmake": run(["cmake", "--version"]).splitlines()[0],
}
(out / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n")
print("RELEASE_WIDE_PERFORMANCE_METADATA", json.dumps(metadata), flush=True)
trees = {}
tmp = tempfile.TemporaryDirectory(prefix="ccsdspack-release-perf-")
try:
    binaries = {}
    envs = {}
    for label, sha in (("baseline", baseline), ("candidate", candidate)):
        tree = Path(tmp.name) / label
        call(["git", "-C", str(repo), "worktree", "add", "--detach", str(tree), sha])
        trees[label] = tree
        assert run(["git", "-C", str(tree), "rev-parse", "HEAD"]).strip() == sha
        build = tree / "build-release-compare"
        call(["cmake", "-S", str(tree), "-B", str(build),
              "-DCMAKE_BUILD_TYPE=Release", "-DCCSDSPACK_BUILD_BENCHMARKS=OFF"])
        call(["cmake", "--build", str(build), "--target", "CCSDSPack", "--parallel", "2"])
        lib = tree / "lib/libccsdspack.so"
        assert lib.is_file(), str(lib)
        footprint = {
            "label": label, "cpp_shared_bytes": lib.stat().st_size,
            "cpp_shared_sha256": hashlib.sha256(lib.read_bytes()).hexdigest()
        }
        c_lib = build / "lib/libccsdspack_c.so"
        if c_lib.is_file():
            footprint["c_shared_bytes"] = c_lib.stat().st_size
            footprint["c_shared_sha256"] = hashlib.sha256(c_lib.read_bytes()).hexdigest()
        metadata[label + "_footprint"] = footprint
        binary = Path(tmp.name) / (label + "-benchmark")
        call(["g++", "-std=c++17", "-O3", "-DNDEBUG", str(source),
              "-I" + str(tree / "inc"), "-L" + str(tree / "lib"),
              "-Wl,-rpath," + str(tree / "lib"),
              "-lccsdspack", "-o", str(binary)])
        binaries[label] = binary
        envs[label] = dict(os.environ, LD_LIBRARY_PATH=str(tree / "lib") + ":" + str(build / "lib"))
    (out / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n")
    print("RELEASE_WIDE_FOOTPRINT", json.dumps({
        x: metadata[x + "_footprint"] for x in ("baseline", "candidate")}), flush=True)
    def measure(label, filename):
        content = run(["taskset", "-c", str(cpu), str(binaries[label]), label], env=envs[label])
        (out / filename).write_text(content)
        assert "CCSDSPACK_PROTOCOL_BENCHMARK:PASS" in content
        rows = list(csv.DictReader(line for line in content.splitlines()
                                   if not line.startswith("CCSDSPACK_")))
        keys = {(r["operation"], r["variant"]): r for r in rows}
        assert len(rows) == len(keys) == 21, len(rows)
        return keys
    samples = {}
    drifts = {}
    changes = {}
    for rep in range(1, 6):
        # Same CPU: candidate bracketed by same-build baselines; an A/A drift control.
        left = measure("baseline", f"pair-{rep}-baseline-before.csv")
        test = measure("candidate", f"pair-{rep}-candidate.csv")
        right = measure("baseline", f"pair-{rep}-baseline-after.csv")
        assert left.keys() == test.keys() == right.keys()
        for key in left:
            before, after, cand = [float(v["ns_per_op"]) for v in (left[key], right[key], test[key])]
            assert before > 0 and after > 0 and cand > 0
            reference = (before + after) / 2.0
            changes.setdefault(key, []).append(100.0 * (cand / reference - 1.0))
            drifts.setdefault(key, []).append(100.0 * (after / before - 1.0))
            b_alloc = (float(left[key]["allocations_per_op"]), float(left[key]["allocated_bytes_per_op"]))
            a_alloc = (float(test[key]["allocations_per_op"]), float(test[key]["allocated_bytes_per_op"]))
            assert b_alloc == (float(right[key]["allocations_per_op"]),
                               float(right[key]["allocated_bytes_per_op"]))
            samples.setdefault(key, []).append((before, cand, after, b_alloc, a_alloc))
    summary = []
    with (out / "summary.csv").open("w", newline="") as fd:
        wr = csv.writer(fd)
        wr.writerow(["operation", "variant", "baseline_median_ns", "candidate_median_ns",
                     "median_paired_percent", "mean_paired_percent", "sample_sd_pp",
                     "minimum_percent", "maximum_percent", "max_abs_AA_drift_percent",
                     "baseline_allocations_per_op", "candidate_allocations_per_op",
                     "baseline_alloc_bytes_per_op", "candidate_alloc_bytes_per_op",
                     "allocation_regression"])
        for key, pairs in sorted(samples.items()):
            v, drift = changes[key], drifts[key]
            base_alloc, cand_alloc = pairs[0][3], pairs[0][4]
            assert all(p[3] == base_alloc and p[4] == cand_alloc for p in pairs), (key, pairs)
            regression = any(a[0] > b[0] or a[1] > b[1] for _, _, _, b, a in pairs)
            record = {
                "operation": key[0], "variant": key[1],
                "baseline_median_ns": statistics.median((a + c) / 2.0 for a, b, c, _, _ in pairs),
                "candidate_median_ns": statistics.median(b for a, b, c, _, _ in pairs),
                "median_paired_percent": statistics.median(v),
                "mean_paired_percent": statistics.mean(v), "sample_sd_pp": statistics.stdev(v),
                "minimum_percent": min(v), "maximum_percent": max(v),
                "max_abs_AA_drift_percent": max(abs(x) for x in drift),
                "baseline_allocations_per_op": base_alloc[0],
                "candidate_allocations_per_op": cand_alloc[0],
                "baseline_alloc_bytes_per_op": base_alloc[1],
                "candidate_alloc_bytes_per_op": cand_alloc[1],
                "allocation_regression": regression, "five_paired_percent": v
            }
            summary.append(record)
            wr.writerow([record[k] for k in (
                "operation", "variant", "baseline_median_ns", "candidate_median_ns",
                "median_paired_percent", "mean_paired_percent", "sample_sd_pp",
                "minimum_percent", "maximum_percent", "max_abs_AA_drift_percent",
                "baseline_allocations_per_op", "candidate_allocations_per_op",
                "baseline_alloc_bytes_per_op", "candidate_alloc_bytes_per_op",
                "allocation_regression")])
            print("RELEASE_WIDE_COMPARISON", json.dumps(record), flush=True)
    (out / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    print("CCSDSPACK_RELEASE_WIDE_PERFORMANCE:PASS", flush=True)
finally:
    for tree in trees.values():
        subprocess.run(["git", "-C", str(repo), "worktree", "remove", "--force", str(tree)], check=False)
    tmp.cleanup()
