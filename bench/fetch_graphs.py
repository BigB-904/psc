#!/usr/bin/env python3
"""Download selected directed graphs from the authors' Dropbox.

Usage: python3 bench/fetch_graphs.py HH5 CH5 LJ SQR REC
Keys are the ones in scripts/graphs.py (dir_graphs).
"""
import os
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scripts"))
from graphs import GRAPH_DIR, dir_graphs  # noqa: E402

os.makedirs(GRAPH_DIR, exist_ok=True)
for key in sys.argv[1:]:
    name, url = dir_graphs[key]
    out = os.path.join(GRAPH_DIR, f"{name}.bin")
    if os.path.exists(out):
        print(f"[have] {key} {os.path.getsize(out) / 1e6:.0f} MB", flush=True)
        continue
    part = out + ".part"
    print(f"[get ] {key} -> {out}", flush=True)
    # dl=0 returns Dropbox's preview page; dl=1 returns the file itself.
    r = subprocess.run(["curl", "-L", "--fail", "-sS", "-o", part, url.replace("dl=0", "dl=1")])
    if r.returncode != 0:
        print(f"[FAIL] {key}: curl exit {r.returncode}", flush=True)
        continue
    with open(part, "rb") as f:
        head = f.read(64)
    if head.lstrip().lower().startswith(b"<"):
        print(f"[FAIL] {key}: got an HTML page, not a graph", flush=True)
        os.remove(part)
        continue
    os.replace(part, out)
    print(f"[done] {key} {os.path.getsize(out) / 1e6:.0f} MB", flush=True)
