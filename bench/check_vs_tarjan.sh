#!/usr/bin/env bash
# Sanity check: run the paper's SCC (VGC on) and sequential Tarjan on each graph,
# compare the number of SCCs and the largest SCC size, and report times.
# Usage: bench/check_vs_tarjan.sh [repeats] graph1.bin graph2.bin ...
set -u
cd "$(dirname "$0")/.."
T=${1:-3}; shift
ulimit -s unlimited
printf "%-24s %10s %11s %9s %9s %9s %9s %s\n" graph n m ours_s ours1_s tarjan_s n_scc match
for G in "$@"; do
  o=$(src/scc "$G" -local_reach -local_scc -t "$T" -status)
  o1=$(PARLAY_NUM_THREADS=1 src/scc "$G" -local_reach -local_scc -t 1)
  t=$(baselines/tarjan_scc/tarjan_scc "$G" -t "$T" -status)
  n=$(grep -oP "vertices: \K[0-9]+" <<<"$o"); m=$(grep -oP "edges: \K[0-9]+" <<<"$o")
  oa=$(grep -oP "^average cost \K[0-9.e-]+" <<<"$o")
  o1a=$(grep -oP "^average cost \K[0-9.e-]+" <<<"$o1")
  ta=$(grep -oP "^average cost \K[0-9.e-]+" <<<"$t")
  on=$(grep -oP "n_scc = \K[0-9]+" <<<"$o"); ol=$(grep -oP "has \K[0-9]+" <<<"$o")
  tn=$(tail -2 <<<"$t" | head -1); tl=$(tail -1 <<<"$t")
  ok=$([[ "$on" == "$tn" && "$ol" == "$tl" ]] && echo OK || echo "MISMATCH($on/$ol vs $tn/$tl)")
  printf "%-24s %10s %11s %9.3f %9.3f %9.3f %9s %s\n" "$(basename "$G" .bin)" "$n" "$m" "$oa" "$o1a" "$ta" "$on" "$ok"
done
