#!/usr/bin/env python3
"""Summarize a tau sweep CSV: per (graph, threads), median time at tau=512,
the best (oracle) tau, its time, and how much tau=512 loses vs the oracle.
Also prints the full median-time table so trends (Fig. 11) can be read off.
Usage: python3 bench/summarize_tau.py bench/results/tau_sweep_<host>.csv
"""
import csv
import statistics
import sys
from collections import defaultdict

times = defaultdict(list)
for r in csv.DictReader(open(sys.argv[1])):
    times[(r["graph"], int(r["threads"]), int(r["tau"]))].append(float(r["seconds"]))
med = {k: statistics.median(v) for k, v in times.items()}

graphs = sorted({k[0] for k in med})
threads = sorted({k[1] for k in med})
taus = sorted({k[2] for k in med})

print(f"{'graph':<22}{'P':>3}{'t(512)':>9}{'best_tau':>10}{'t(best)':>9}{'512/best':>9}{'t(tau=1)':>10}")
for g in graphs:
    for p in threads:
        row = {t: med[(g, p, t)] for t in taus if (g, p, t) in med}
        if not row:
            continue
        bt = min(row, key=row.get)
        t512 = row.get(512, float("nan"))
        print(f"{g:<22}{p:>3}{t512:>9.3f}{bt:>10}{row[bt]:>9.3f}{t512 / row[bt]:>9.2f}{row.get(1, float('nan')):>10.3f}")

print("\nMedian seconds by tau (columns = log2 tau):")
print(f"{'graph':<22}{'P':>3}" + "".join(f"{t.bit_length() - 1:>7}" for t in taus))
for g in graphs:
    for p in threads:
        cells = [med.get((g, p, t)) for t in taus]
        print(f"{g:<22}{p:>3}" + "".join(f"{c:>7.2f}" if c is not None else f"{'-':>7}" for c in cells))
