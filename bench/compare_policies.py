#!/usr/bin/env python3
"""Compare tau policies with an interleaved protocol (robust to machine noise).

For each graph and thread count, every policy is run once per outer repetition,
in a fixed order, so slow phases of the machine hit all policies equally.
Each invocation does one warm-up + T timed runs; one CSV row per timed run.
"fixed_best" uses the best fixed tau for that graph/threads from a tau sweep CSV.

Usage:
  python3 bench/compare_policies.py OUT.csv SWEEP.csv "1 4" REPS T graph1.bin ...
  python3 bench/compare_policies.py --summary OUT.csv
"""
import csv
import math
import os
import re
import socket
import statistics
import subprocess
import sys
from collections import defaultdict

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
POLICIES = {
    "fixed512": ["-tau_policy", "fixed", "-tau", "512"],
    "authors": ["-tau_policy", "authors", "-tau", "512"],
    "parallel": ["-tau_policy", "parallel"],
    "growth": ["-tau_policy", "growth"],
}


def best_fixed_tau(sweep_csv):
    times = defaultdict(list)
    for r in csv.DictReader(open(sweep_csv)):
        times[(r["graph"], int(r["threads"]), int(r["tau"]))].append(float(r["seconds"]))
    best = {}
    for (g, p, t), v in times.items():
        m = statistics.median(v)
        if (g, p) not in best or m < best[(g, p)][1]:
            best[(g, p)] = (t, m)
    return {k: v[0] for k, v in best.items()}


def run(out, sweep, threads, reps, t, graphs):
    best = best_fixed_tau(sweep)
    host = socket.gethostname()
    commit = subprocess.run(["git", "log", "-1", "--format=%h", "--", "src"], cwd=ROOT,
                            capture_output=True, text=True).stdout.strip()
    new = not os.path.exists(out) or os.path.getsize(out) == 0
    f = open(out, "a", newline="")
    w = csv.writer(f)
    if new:
        w.writerow(["host", "commit", "graph", "threads", "policy", "args", "rep", "seconds"])
    for gpath in graphs:
        g = os.path.basename(gpath)[:-4]
        for p in threads:
            pols = dict(POLICIES)
            if (g, p) in best:
                pols["fixed_best"] = ["-tau_policy", "fixed", "-tau", str(best[(g, p)])]
            sel = os.environ.get("POLICIES")  # e.g. POLICIES=fixed512,fixed_best,growth
            if sel:
                pols = {k: v for k, v in pols.items() if k in sel.split(",")}
            for rep in range(reps):
                for name, args in pols.items():
                    cmd = ["taskset", "-c", f"0-{p - 1}", f"{ROOT}/src/scc", gpath,
                           "-local_reach", "-local_scc", "-t", str(t)] + args
                    env = dict(os.environ, PARLAY_NUM_THREADS=str(p))
                    o = subprocess.run(cmd, capture_output=True, text=True, env=env).stdout
                    secs = re.findall(r"^scc cost: ([0-9.e-]+)", o, re.M)
                    for i, s in enumerate(secs):
                        w.writerow([host, commit, g, p, name, " ".join(args), rep * t + i + 1, s])
                    f.flush()
                    print(f"{g} P={p} rep={rep} {name} done", file=sys.stderr, flush=True)
    f.close()


def summary(out):
    times = defaultdict(list)
    for r in csv.DictReader(open(out)):
        times[(r["graph"], int(r["threads"]), r["policy"])].append(float(r["seconds"]))
    med = {k: statistics.median(v) for k, v in times.items()}
    pols = ["fixed512", "fixed_best", "authors", "parallel", "growth"]
    keys = sorted({(g, p) for g, p, _ in med})
    print(f"{'graph':<20}{'P':>3}" + "".join(f"{x:>12}" for x in pols) + "   (median s; growth/512)")
    ratios = defaultdict(list)
    for g, p in keys:
        base = med.get((g, p, "fixed512"))
        cells = []
        for x in pols:
            v = med.get((g, p, x))
            cells.append(f"{v:>12.3f}" if v is not None else f"{'-':>12}")
            if v is not None and base:
                ratios[(x, p)].append(v / base)
        gr = med.get((g, p, "growth"))
        print(f"{g:<20}{p:>3}" + "".join(cells) + (f"   {gr / base:.2f}" if gr and base else ""))
    print("\nGeometric mean of time relative to fixed512 (lower is better):")
    for p in sorted({p for _, p in keys}):
        line = f"  P={p}: "
        for x in pols:
            r = ratios.get((x, p))
            if r:
                line += f"{x} {math.exp(sum(map(math.log, r)) / len(r)):.3f}   "
        print(line)
    n = statistics.median(len(v) for v in times.values())
    print(f"\n(samples per config: {n:.0f})")


if __name__ == "__main__":
    if sys.argv[1] == "--summary":
        summary(sys.argv[2])
    else:
        run(sys.argv[1], sys.argv[2], [int(x) for x in sys.argv[3].split()],
            int(sys.argv[4]), int(sys.argv[5]), sys.argv[6:])
