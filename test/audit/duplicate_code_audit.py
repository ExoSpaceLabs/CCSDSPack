#!/usr/bin/env python3
"""Read-only clone inventory. No external dependencies; not a semantic proof."""
import collections
import hashlib
import itertools
import json
import pathlib
import re
import subprocess
import sys

root = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2]).resolve()
out.mkdir(parents=True, exist_ok=True)
def git(*args):
    return subprocess.check_output(["git", "-C", str(root), *args])
sha = git("rev-parse", "HEAD").decode().strip()
paths = git("ls-files", "-z").decode().strip("\0").split("\0")
groups = collections.defaultdict(list)
texts = {}
scope = collections.Counter()
c_ext = {".c", ".cpp", ".h", ".hpp", ".cc", ".cxx", ".hh"}
line_ext = {".py", ".sh", ".cmake", ".in", ".yml", ".yaml", ".cfg"}
def category(p):
    if p.startswith(("src/", "inc/")):
        return "production"
    if p.startswith("test/"):
        return "tests"
    if p.startswith("example/"):
        return "examples"
    return "build/support"
for p in paths:
    data = (root / p).read_bytes()
    groups[hashlib.sha256(data).hexdigest()].append(p)
    suffix = pathlib.Path(p).suffix
    if suffix in c_ext or suffix in line_ext or pathlib.Path(p).name in {"CMakeLists.txt", "Dockerfile"}:
        texts[p] = data.decode("utf-8")
        scope[(category(p), "C/C++" if suffix in c_ext else "support")] += 1

token_re = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[a-zA-Z_]\w*|(?:0[xX][0-9a-fA-F]+|\d+(?:\.\d+)?)(?:[uUlLfF]+)?|::|->|==|!=|<=|>=|&&|\|\||<<|>>|\+\+|--|\+=|-=|[^\s]', re.S)
keywords = set("alignas alignof auto bool break case catch char class const constexpr continue default delete do double else enum explicit extern false float for friend if inline int long namespace new noexcept nullptr operator private protected public register return short signed sizeof static static_assert struct switch template this throw true try typedef typename union unsigned using virtual void volatile while uint8_t uint16_t uint32_t uint64_t size_t std".split())
def tokens(text):
    exact, norm, lines = [], [], []
    line, last = 1, 0
    for m in token_re.finditer(text):
        line += text.count("\n", last, m.start())
        v = m.group()
        if not v.startswith(("//", "/*")):
            exact.append(v)
            norm.append(v if v in keywords else ("ID" if re.fullmatch(r"[a-zA-Z_]\w*", v) else "LIT" if v[0].isdigit() or v[0] in "\"'" else v))
            lines.append(line)
        line += v.count("\n")
        last = m.end()
    return exact, norm, lines

code = {p: tokens(t) for p,t in texts.items() if pathlib.Path(p).suffix in c_ext}
def scan(seqs, threshold, line_min, label):
    # Seed with a stable 64-bit rolling hash of token IDs, confirm every
    # candidate by exact token comparison. Skip highly repetitive seeds.
    ids = {}
    seqids = {}
    for p,(s,lines) in seqs.items():
        seqids[p] = [ids.setdefault(v, len(ids)+1) for v in s]
    base, mask = 1000003, (1<<64)-1
    factor = pow(base,threshold-1,1<<64)
    index = collections.defaultdict(list)
    for p,s in seqids.items():
        if len(s)<threshold: continue
        h=0
        for v in s[:threshold]: h=(h*base+v)&mask
        index[h].append((p,0))
        for i in range(1,len(s)-threshold+1):
            h=((h-s[i-1]*factor)*base+s[i+threshold-1])&mask
            index[h].append((p,i))
    result=[]; skipped=0; seen=set()
    for occ in index.values():
        if len(occ)<2: continue
        if len(occ)>80:
            skipped+=1; continue
        for (p,i),(q,j) in itertools.combinations(occ,2):
            x,y=seqids[p],seqids[q]
            if p==q and abs(j-i)<threshold: continue
            if x[i:i+threshold]!=y[j:j+threshold]: continue
            if i and j and x[i-1]==y[j-1]: continue
            n=threshold
            maxn=min(len(x)-i,len(y)-j,abs(j-i) if p==q else 10**9)
            while n<maxn and x[i+n]==y[j+n]: n+=1
            a,b=seqs[p][1],seqs[q][1]
            if a[i+n-1]-a[i]+1<line_min or b[j+n-1]-b[j]+1<line_min: continue
            key=(p,a[i],a[i+n-1],q,b[j],b[j+n-1])
            if key in seen: continue
            seen.add(key)
            result.append(dict(kind=label,units=n,a=p,a_start=a[i],a_end=a[i+n-1],b=q,b_start=b[j],b_end=b[j+n-1],a_category=category(p),b_category=category(q)))
    result.sort(key=lambda x:-x["units"])
    return result,skipped

exact,es=scan({p:(x[0],x[2]) for p,x in code.items()},50,6,"exact-token")
norm,ns=scan({p:(x[1],x[2]) for p,x in code.items()},75,8,"normalized-token")
# Avoid counting exact clones again when fully contained in the same pair.
by_pair=collections.defaultdict(list)
for r in exact: by_pair[(r["a"],r["b"])].append(r)
near=[r for r in norm if not any(e["a_start"]<=r["a_start"] and e["a_end"]>=r["a_end"] and e["b_start"]<=r["b_start"] and e["b_end"]>=r["b_end"] for e in by_pair[(r["a"],r["b"])])]
line_seqs={}
for p,t in texts.items():
    if p in code: continue
    s=[]; ln=[]
    for i,l in enumerate(t.splitlines(),1):
        l=l.strip()
        if l and not l.startswith("#"):
            s.append(re.sub(r"\s+"," ",l)); ln.append(i)
    line_seqs[p]=(s,ln)
lines,ls=scan(line_seqs,8,8,"exact-support-lines")
same=[v for v in groups.values() if len(v)>1]
report={"sha":sha,"tracked_files":len(paths),"scanned_files":len(texts),"c_cpp_files":len(code),"c_cpp_tokens":sum(len(x[0]) for x in code.values()),"scope":[{"category":k[0],"language":k[1],"files":v} for k,v in sorted(scope.items())],"identical_files":same,"thresholds":{"exact_tokens":50,"normalized_tokens":75,"support_lines":8,"max_seed_occurrences":80},"skipped_high_frequency_seeds":{"exact":es,"normalized":ns,"support":ls},"exact":exact,"normalized_noncontained":near,"support":lines}
(out/"clone-inventory.json").write_text(json.dumps(report,indent=2))
summary={k:v for k,v in report.items() if k not in ("exact","normalized_noncontained","support")}
summary["counts"]={k:len(report[k]) for k in ("exact","normalized_noncontained","support")}
print("DUPLICATE_AUDIT_SUMMARY "+json.dumps(summary))
for key in ("exact","normalized_noncontained","support"):
    for bucket,pred in (("production",lambda r:r["a_category"]==r["b_category"]=="production"),("cross",lambda r:"production" in (r["a_category"],r["b_category"]) and r["a_category"]!=r["b_category"]),("support",lambda r:"production" not in (r["a_category"],r["b_category"]))):
        for r in [r for r in report[key] if pred(r)][:25 if bucket=="production" else 10]:
            print("DUPLICATE_AUDIT_CLONE "+json.dumps(r))
print("CCSDSPACK_DUPLICATE_CODE_AUDIT:PASS")
