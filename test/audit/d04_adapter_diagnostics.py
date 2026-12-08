#!/usr/bin/env python3
"""Pinned D-04 diagnostic: compare instructions and same-runner alternating timings."""
import csv
import difflib
import hashlib
import json
import os
import pathlib
import re
import statistics
import subprocess
import sys

repo = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
refs = dict(item.split("=", 1) for item in sys.argv[3:])
assert list(refs) == ["baseline", "primary", "pus"]
source = repo / "test/performance/protocol_benchmark.cpp"
digest = hashlib.sha256(source.read_bytes()).hexdigest()
assert digest == "b1d79048d1b12f0faa4d13061d8b5bbf58eff828e48f9d25cc2a06c0ea0565d5"
def run(args, **kw):
    return subprocess.check_output(args, text=True, **kw)
cpu = min(os.sched_getaffinity(0))
meta = dict(refs=refs, benchmark_sha256=digest, cpu=cpu,
            compiler=run(["g++", "--version"]).splitlines()[0],
            kernel=run(["uname", "-r"]).strip())
print("D04_DIAGNOSTIC_METADATA", json.dumps(meta), flush=True)
(out / "metadata.json").write_text(json.dumps(meta, indent=2))
trees, exe, envs, functions = {}, {}, {}, {}
try:
    for label, sha in refs.items():
        tree = out / ("tree-" + label)
        subprocess.check_call(["git", "-C", str(repo), "worktree", "add", "--detach", str(tree), sha])
        trees[label] = tree
        assert run(["git", "-C", str(tree), "rev-parse", "HEAD"]).strip() == sha
        build = tree / "build"
        subprocess.check_call(["cmake", "-S", str(tree), "-B", str(build),
            "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
            "-DCCSDSPACK_BUILD_BENCHMARKS=OFF"])
        subprocess.check_call(["cmake", "--build", str(build), "--target", "CCSDSPack", "--parallel", "2"])
        lib = tree / "lib/libccsdspack.so"
        assert lib.is_file()
        (out / (label + "-compile_commands.json")).write_bytes((build / "compile_commands.json").read_bytes())
        asm = run(["objdump", "-d", "-C", "--no-show-raw-insn", str(lib)])
        (out / (label + "-disassembly.txt")).write_text(asm)
        (out / (label + "-symbols.txt")).write_text(run(["nm", "-C", "-S", "--size-sort", str(lib)]))
        (out / (label + "-library.sha256")).write_text(hashlib.sha256(lib.read_bytes()).hexdigest() + "\n")
        parsed = {}
        name = None
        for line in asm.splitlines():
            m = re.match(r"^([0-9a-f]+) <(.+)>:$", line)
            if m:
                name = m.group(2)
                parsed[name] = []
                continue
            ins = re.match(r"^\s*[0-9a-f]+:\s+(.+)$", line)
            if name is None or not ins:
                continue
            # Normalize absolute instruction/target addresses, preserving
            # opcode, operands, branch labels and symbolic call targets.
            s = ins.group(1).strip()
            s = re.sub(r"\b[0-9a-f]+ (?=<[^>]+>)", "", s)
            s = re.sub(r"[-+]?0x[0-9a-f]+\(%rip\)", "RIP(%rip)", s)
            parsed[name].append(s)
        functions[label] = parsed
        binary = out / ("benchmark-" + label)
        subprocess.check_call(["g++", "-std=c++17", "-O3", "-DNDEBUG",
            str(source), "-I" + str(tree / "inc"), "-L" + str(tree / "lib"),
            "-Wl,-rpath," + str(tree / "lib"), "-lccsdspack", "-o", str(binary)])
        exe[label] = binary
        envs[label] = dict(os.environ, LD_LIBRARY_PATH=str(tree / "lib") + ":" + str(build / "lib"))
    targets = [
        "ccsds::Manager::getApplicationDataBuffer()",
        "ccsds::Header::serialize() const",
        "ccsds::pus::rev_a::TmHeader::deserialize(",
        "ccsds::pus::rev_c::TmHeader::deserialize(",
        "ccsds::pus::rev_a::TcHeader::deserialize(",
        "ccsds::Validator::validate("
    ]
    for label in ("primary", "pus"):
        diff_all = []
        for target in targets:
            keys = [k for k in functions["baseline"] if k.startswith(target)
                    and "[clone" not in k and "@plt" not in k]
            for name in keys:
                if name not in functions[label]:
                    print("D04_CODEGEN_MISSING", label, name, flush=True)
                    continue
                a, b = functions["baseline"][name], functions[label][name]
                d = list(difflib.unified_diff(a, b, fromfile="baseline " + name,
                                             tofile=label + " " + name, n=2))
                diff_all.extend(d)
                calls = lambda x: [s for s in x if re.match(r"call[q]?\s", s)]
                print("D04_CODEGEN", json.dumps(dict(candidate=label, symbol=name,
                    baseline_instructions=len(a), candidate_instructions=len(b),
                    normalized_equal=a == b, baseline_calls=calls(a),
                    candidate_calls=calls(b), diff_lines=len(d))), flush=True)
                if d and ("getApplicationDataBuffer()" in name or "TmHeader::deserialize(" in name):
                    print("\n".join(d[:80]), flush=True)
        (out / (label + "-normalized-diff.txt")).write_text("\n".join(diff_all))
    # Execute only compiled benchmarks after building all three libraries.
    # Rotate ordering and include baseline-vs-baseline control. No pooling
    # with historical campaigns: this is a distinct, CPU-pinned experiment.
    def measure(label, filename):
        s = run(["taskset", "-c", str(cpu), str(exe[label]), label], env=envs[label])
        (out / filename).write_text(s)
        assert "CCSDSPACK_PROTOCOL_BENCHMARK:PASS" in s
        rows = list(csv.DictReader(l for l in s.splitlines() if not l.startswith("CCSDSPACK_")))
        result = {(r["operation"], r["variant"]): r for r in rows}
        assert len(result) == 21
        return result
    changes = {label: {} for label in ("primary", "pus", "aa")}
    for i in range(5):
        order = ["baseline", "primary", "pus", "baseline"] if i % 2 == 0 else ["baseline", "pus", "primary", "baseline"]
        if i % 2:
            order.reverse()
        rows = [measure(label, f"round-{i+1}-{k+1}-{label}.csv") for k, label in enumerate(order)]
        left, right = rows[0], rows[-1]
        for label in changes:
            other = right if label == "aa" else rows[order.index(label)]
            for key, a in left.items():
                b = other[key]
                if label == "aa":
                    base_ns = float(a["ns_per_op"])
                else:
                    base_ns = (float(a["ns_per_op"]) + float(right[key]["ns_per_op"])) / 2.0
                ratio = 100.0 * (float(b["ns_per_op"]) / base_ns - 1.0)
                changes[label].setdefault(key, []).append(ratio)
                if label != "aa":
                    assert float(b["allocations_per_op"]) == float(a["allocations_per_op"])
                    assert float(b["allocated_bytes_per_op"]) == float(a["allocated_bytes_per_op"])
    summary = []
    for label, ops in changes.items():
        for key, vals in sorted(ops.items()):
            row = dict(candidate=label, operation=key[0], variant=key[1],
                       median_percent=statistics.median(vals), runs=vals)
            summary.append(row)
            print("D04_ALTERNATING", json.dumps(row), flush=True)
    (out / "alternating-summary.json").write_text(json.dumps(summary, indent=2))
    print("CCSDSPACK_D04_ADAPTER_DIAGNOSTICS:PASS", flush=True)
finally:
    for tree in trees.values():
        subprocess.run(["git", "-C", str(repo), "worktree", "remove", "--force", str(tree)], check=False)
