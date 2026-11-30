#!/usr/bin/env bash
# Exp4-style tau sweep (paper Sec 6.3, Fig. 11), scaled to this machine.
# Appends one CSV row per timed repeat; rerunning skips configs already done.
# Usage: bench/tau_sweep.sh OUT.csv "1 2 4" REPEATS graph1.bin graph2.bin ...
set -u
cd "$(dirname "$0")/.."
OUT=$1; THREADS=$2; T=$3; shift 3
TAUS=${TAUS:-$(for i in $(seq 0 17); do echo $((1 << i)); done)}  # override: TAUS="16 512 ..."
HOST=$(hostname); COMMIT=$(git log -1 --format=%h -- src)  # version of the algorithm code only
mkdir -p "$(dirname "$OUT")"
if [ ! -s "$OUT" ]; then
  echo "host,commit,graph,n,m,threads,tau,rep,seconds" > "$OUT"
  { date -Is; lscpu | grep -E "Model name|^CPU\(s\)"; uname -r; g++ --version | head -1; git rev-parse HEAD; } > "${OUT%.csv}.meta.txt"
fi
for G in "$@"; do
  g=$(basename "$G" .bin)
  for P in $THREADS; do
    cores="0-$((P - 1))"
    for tau in $TAUS; do
      grep -q "^$HOST,$COMMIT,$g,[0-9]*,[0-9]*,$P,$tau," "$OUT" && continue
      o=$(PARLAY_NUM_THREADS=$P timeout 900 taskset -c "$cores" src/scc "$G" -local_reach -local_scc -tau_policy fixed -tau "$tau" -t "$T")
      if [ $? -ne 0 ]; then echo "FAIL $g P=$P tau=$tau" >&2; continue; fi
      n=$(grep -oP "vertices: \K[0-9]+" <<<"$o"); m=$(grep -oP "edges: \K[0-9]+" <<<"$o")
      grep -oP "^scc cost: \K[0-9.e-]+" <<<"$o" | awk -v p="$HOST,$COMMIT,$g,$n,$m,$P,$tau" '{print p "," NR "," $1}' >> "$OUT"
      echo "$(date +%T) $g P=$P tau=$tau done" >&2
    done
  done
done
echo "SWEEP FINISHED" >&2
