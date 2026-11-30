# Adaptive Granularity Control and Multi-Backend Parallel SCC

This project extends the parallel strongly connected components (SCC) algorithm from the SIGMOD 2023 paper
**"Parallel Strong Connectivity Based on Faster Reachability"** (Wang, Dong, Gu, Sun).
It builds on the authors' official code, [ucrparlay/Parallel-Strong-Connectivity](https://github.com/ucrparlay/Parallel-Strong-Connectivity).

It has four goals:

1. **Adaptive τ for Vertical Granularity Control (VGC).** The paper uses a fixed τ = 512 and names a dynamic τ as future work (Sec. 6.3 and Sec. 8). This project sets τ at run time from signals such as the frontier size, the edge/vertex ratio m/n and the number of threads P.
2. **An OpenMP implementation** of the algorithm. The original uses ParlayLib's work-stealing scheduler.
3. **An MPI implementation** for distributed memory, run on several machines.
4. **An OpenCL implementation** for GPUs.

---

## Background

An SCC is a maximal set of vertices in a directed graph where every vertex can reach every other vertex.
The paper's algorithm is based on BGSS (Blelloch, Gu, Shun, Sun). It processes the vertices in batches of doubling size and runs forward and backward reachability searches from each batch.

On graphs with a large diameter, such as k-NN and lattice graphs, plain parallel BFS needs one global synchronization per BFS level, which is very slow. The paper adds two ideas:

- **Vertical Granularity Control (VGC).** Each frontier vertex runs a small local search, several hops deep, until it has done about **τ** units of work. This cuts the number of global rounds.
- **Parallel hash bag.** A concurrent data structure that holds the frontier and resizes itself.

τ trades scheduling overhead against load balance. The paper chooses it empirically and observes that the best value depends on the graph and on P. That observation is the motivation for an adaptive τ.

## Project status

| Phase | Description | Status |
|---|---|---|
| 1 | Baseline: build, correctness checks against Tarjan, τ sweep (paper Exp. 4) | τ sweep done on 5 graphs; round counts and more graphs next |
| 2 | Adaptive τ policies (`-tau_policy`) | 4 policies implemented and verified; first results on 4 cores; many-core runs next |
| 3 | OpenMP port | planned |
| 4 | MPI (distributed) version | planned |
| 5 | OpenCL (GPU) version | planned |

## Repository layout

| Path | Contents | Origin |
|---|---|---|
| `src/` | SCC, connectivity and LE-lists implementations; this project's changes go here | original, extended here |
| `bench/` | Benchmark and correctness scripts, results | this project |
| `bench/results/` | Raw CSV results with machine metadata | this project |
| `scripts/` | The paper's experiment scripts (Exp. 1–6) | original |
| `baselines/` | Tarjan, GBBS, iSpan, MultiStep | original (submodules) |
| `parlaylib/` | ParlayLib (fork-join scheduler and primitives) | original (submodule) |
| `docs/ORIGINAL_README.md` | The paper authors' README with full reproduction instructions | original |

## Build

Tested on Ubuntu 26.04 (WSL2), g++ 15.2, OpenMPI 5.0.10.

```bash
git clone --recurse-submodules https://github.com/BigB-904/psc.git
cd psc/src && make scc scc_serial scc_round
cd ../baselines/tarjan_scc && make SERIAL=1
```

## Usage

Download graphs (keys from `scripts/graphs.py`, stored in `data/`):

```bash
python3 bench/fetch_graphs.py HH5 CH5 LJ SQR REC
```

Run SCC with VGC enabled:

```bash
PARLAY_NUM_THREADS=4 src/scc data/soc-LiveJournal1.bin -local_reach -local_scc -tau 512 -t 3 -status
```

Correctness and timing check against sequential Tarjan:

```bash
bench/check_vs_tarjan.sh 3 data/*.bin
```

τ sweep (τ = 2^0 … 2^17 at several thread counts; resumable, one CSV row per repeat):

```bash
bench/tau_sweep.sh bench/results/tau_sweep_$(hostname).csv "4 2 1" 3 data/*.bin
python3 bench/summarize_tau.py bench/results/tau_sweep_$(hostname).csv
```

## First results

Machine: Intel Core i5-7500 (4 cores / 4 threads), 16 GB RAM, WSL2. Times are in seconds (mean of 3 runs), τ = 512, VGC on.
The SCC count and largest SCC size match Tarjan's on every graph.

| Graph | Type | n | m | 4 threads | 1 thread | Tarjan | #SCC |
|---|---|---|---|---|---|---|---|
| HH5 | k-NN | 2.0M | 10.2M | 2.010 | 4.670 | 0.512 | 94,010 |
| CH5 | k-NN | 4.2M | 21.0M | 3.830 | 6.994 | 0.289 | 248,227 |
| LJ | social | 4.8M | 69.0M | 0.693 | 1.257 | 3.039 | 971,232 |
| SQR | lattice | 16.0M | 48.0M | 1.949 | 4.642 | 1.517 | 172,385 |
| REC | lattice | 10.0M | 30.0M | 1.088 | 2.162 | 0.881 | 101,059 |

With only 4 cores, the parallel algorithm beats Tarjan only on the low-diameter social graph (LJ).
This matches the paper: the algorithm does more total work than Tarjan and needs many cores to pay it back. Final benchmarks will run on a machine with more cores.

### τ sweep (paper Exp. 4)

τ = 2^0 … 2^17 at 1, 2 and 4 threads on the same machine, median of 3 runs.
Full data: [`bench/results/tau_sweep_node1.csv`](bench/results/tau_sweep_node1.csv); summary: [`bench/results/tau_sweep_node1.summary.md`](bench/results/tau_sweep_node1.summary.md).

| Graph | Type | Best τ at 1 / 2 / 4 threads | Slowdown of τ = 512 vs best τ (1 / 2 / 4 threads) |
|---|---|---|---|
| HH5 | k-NN | 2^17 / 2^16 / 2^16 | 1.28× / 1.20× / 1.17× |
| CH5 | k-NN | 2^17 / 2^16 / 2^15 | 1.18× / 1.47× / 1.24× |
| LJ | social | 2^4 / 2^5 / 2^9 | 1.23× / 1.08× / 1.00× |
| SQR | lattice | 2^16 / 2^15 / 2^11 | 1.69× / 1.21× / 1.04× |
| REC | lattice | 2^15 / 2^11 / 2^9 | 1.30× / 1.09× / 1.00× |

Observations:

- **No single τ is best everywhere.** The k-NN graphs want a very large τ (2^15–2^17), while the social graph LJ wants a small one (2^4–2^9).
- **The best τ depends on the thread count.** On the lattice graphs it drops from 2^15–2^16 at 1 thread to 2^9–2^11 at 4 threads, which matches the paper's explanation (load balance matters more as P grows).
- **In this sweep, the fixed τ = 512 is on average 1.20× slower (geometric mean) than the best τ for each case**, and up to 1.69× slower. This overstates the headroom: the sweep had only 3 repeats on a noisy machine, and picking the minimum of 18 noisy values favours the oracle. The interleaved re-measurement below gives the real gap: 1.13× at 4 threads and 1.04× at 1 thread.
- **VGC matters most on large-diameter graphs:** on SQR with 4 threads, τ = 1 (almost no local search) is 4.7× slower than the best τ.

## Adaptive τ (Phase 2)

τ is now chosen at the start of every round of every reachability search, by a policy:

| Policy | Rule | Idea |
|---|---|---|
| `fixed` | τ_r = τ (default 512) | the paper |
| `authors` | τ_r = min(⌈W·P / n_front⌉, τ) | the idea left commented out in the original `reach.hpp` |
| `parallel` | τ_r = clamp(⌈W·P / n_front⌉, τ_min, τ_max) | the paper's suggested signals: frontier size and P |
| `growth` | start at τ; after each round, double τ if n_front grew by at most G× (default 2), else halve it; clamp to [τ_min, τ_max] | **new in this project**: feedback on the frontier growth rate |

New options for `src/scc`:

| Option | Meaning |
|---|---|
| `-tau_policy fixed\|authors\|parallel\|growth` | how τ is chosen (default `fixed`) |
| `-tau_min`, `-tau_max` | bounds for adaptive τ (default 16 and 2^17) |
| `-tau_work W` | target edges per worker per round for `authors`/`parallel` (default 16384) |
| `-tau_growth G` | growth threshold for `growth` (default 2) |
| `-tau_deg D` | separate degree threshold for local search (default: same as τ, as in the original code) |
| `-tau_log` | per-round statistics by frontier size: rounds, time, average τ |
| `-verify` | checks the result against a sequential Kosaraju (identical partition) |

All policies give the same SCCs as Kosaraju on all five graphs.

**Results** (i5-7500, 4 cores; interleaved protocol, median of 12 runs; [`bench/results/policies_node1.summary.md`](bench/results/policies_node1.summary.md)).
Geometric mean of run time relative to τ = 512 (lower is better):

| Threads | fixed 512 | best fixed τ (oracle) | authors | parallel | **growth** |
|---|---|---|---|---|---|
| 1 | 1.000 | 0.961 | 1.417 | 1.271 | **0.991** |
| 4 | 1.000 | 0.885 | 1.247 | 1.223 | **0.914** |

- **`growth` is 8.6% faster than τ = 512 at 4 threads**, with no per-graph tuning. That recovers about 75% of the gain of the per-graph oracle τ. It is up to 19% faster (HH5) and never more than 4% slower (within noise).
- **Frontier size alone is a misleading signal.** `authors` and `parallel` are 22–42% slower. On lattices the frontier is wide (thousands of vertices), so these policies shrink τ, but the search is still thousands of rounds long, so every round's fixed cost (about 1–2 ms here) adds up. `-tau_log` shows 5× more rounds on SQR.
- **The gap grows with the thread count** (oracle gap 4% at 1 thread, 13% at 4 threads), as the paper predicts. Many-core runs are needed to measure the effect at scale.

## Benchmarking rules

- Every comparison runs entirely on one machine.
- Each result row records the host, the commit and the thread count; a `.meta.txt` file next to each CSV records the CPU, kernel and compiler.
- Threads are set with `PARLAY_NUM_THREADS` (ParlayLib) or `OMP_NUM_THREADS` (OpenMP) and pinned with `taskset`.

## Credits and license

The original algorithm and code are by **Letong Wang, Xiaojun Dong, Yan Gu and Yihan Sun** (UC Riverside),
released under the MIT License, Copyright (c) 2023 UCR Parallel Algorithm Lab. See [`LICENSE`](LICENSE).
This project's additions are released under the same MIT License.

If you use this work, please cite the original paper:

```bibtex
@article{wang2023parallel,
  author    = {Wang, Letong and Dong, Xiaojun and Gu, Yan and Sun, Yihan},
  title     = {Parallel Strong Connectivity Based on Faster Reachability},
  journal   = {Proceedings of the ACM on Management of Data},
  volume    = {1},
  number    = {2},
  articleno = {114},
  year      = {2023},
  doi       = {10.1145/3589259}
}
```

Paper: [ACM DL](https://dl.acm.org/doi/10.1145/3589259) · [arXiv:2303.04934](https://arxiv.org/abs/2303.04934)
