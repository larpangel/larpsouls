#!/usr/bin/env python3
"""Extract only version-1 Larpsouls animation records from a local UE log."""
import argparse, collections, json, math, pathlib
MARK = "LSAnimTrace: "
KINDS = {"pose", "guard_plan", "event"}
def finite(x):
    return isinstance(x, (int, float)) and not isinstance(x, bool) and math.isfinite(x)
def vector(record, key, n):
    a = record.get(key)
    return isinstance(a, list) and len(a) == n and all(finite(v) for v in a)
def valid(r):
    if not isinstance(r, dict) or r.get("v") != 1 or r.get("kind") not in KINDS:
        return False
    if not all(finite(r.get(k)) for k in ("t", "actor", "serial", "phase")):
        return False
    if r["kind"] == "pose":
        return isinstance(r.get("role"), str) and isinstance(r.get("clip"), str) and all(vector(r,k,3) for k in ("shoulder","elbow","hand","grip","base","tip","visual_base","visual_tip")) and vector(r,"q",4)
    if r["kind"] == "guard_plan":
        return all(finite(r.get(k)) for k in ("other","forecast","gap","error")) and vector(r,"hand",3) and vector(r,"target",3) and vector(r,"q",4)
    return isinstance(r.get("event"),str) and finite(r.get("other")) and finite(r.get("value"))
def reject_constant(value):
    raise ValueError(value)
def extract(lines):
    for line in lines:
        if MARK not in line:
            continue
        try:
            r = json.loads(line.split(MARK,1)[1],parse_constant=reject_constant)
            yield r if valid(r) else None
        except (ValueError, TypeError, OverflowError):
            yield None
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("log",type=pathlib.Path)
    p.add_argument("--output",type=pathlib.Path,help="Write validated records to JSONL; existing file will not be overwritten.")
    args=p.parse_args()
    counts=collections.Counter(); events=collections.Counter(); errors=[]; bad=0
    out=args.output.open("x",encoding="utf-8") if args.output else None
    try:
        with args.log.open(encoding="utf-8",errors="replace") as log:
            for r in extract(log):
                if r is None:
                    bad+=1
                    continue
                counts[r["kind"]]+=1
                if r["kind"]=="event":events[r["event"]]+=1
                elif r["kind"]=="guard_plan":errors.append(r["error"])
                if out:out.write(json.dumps(r,separators=(",",":"),allow_nan=False)+"\n")
    finally:
        if out:out.close()
    print(json.dumps({"records":dict(counts),"events":dict(events),"invalid_trace_lines":bad,
        "mean_guard_target_error":sum(errors)/len(errors) if errors else None},indent=2))
if __name__=="__main__":main()
