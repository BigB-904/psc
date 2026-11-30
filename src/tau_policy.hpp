#pragma once
// Adaptive tau for Vertical Granularity Control (VGC).
//
// tau is the local-search budget of each frontier vertex: the local queue size,
// the edge budget, and the degree threshold for "sparse" vertices.
// The paper fixes tau = 512. Here tau is chosen at the start of every round
// (every sub-round of a reachability search) by a policy:
//
//   fixed    : tau_r = tau                                  (paper default)
//   authors  : tau_r = min(ceil(W * P / n_front), tau)      (the idea left
//              commented out in the original reach.hpp, with per_core = W)
//   parallel : tau_r = clamp(ceil(W * P / n_front), tau_min, tau_max)
//   growth   : feedback on the frontier growth ratio g_r = n_front_{r+1} / n_front_r.
//              Starts each search at tau; if g_r <= G (frontier grows slowly,
//              i.e. a long, large-diameter search) tau doubles, otherwise it
//              halves; always clamped to [tau_min, tau_max].
//
// W is the target work (edges) per worker per round, P the number of workers,
// n_front the current frontier size. A small frontier (little parallelism)
// gets deep local searches; a large frontier gets short ones.
// Finding: frontier size alone misleads on lattices (wide frontier, but still
// thousands of rounds), which is why the growth policy was added.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "parlay/parallel.h"

enum class TauPolicy { FIXED, AUTHORS, PARALLEL, GROWTH };

// Local queues are stack arrays (NodeId Q[tau]); keep them well below the
// 8 MB default thread stack.
constexpr size_t TAU_HARD_MAX = size_t(1) << 18;

struct TauConfig {
  TauPolicy policy = TauPolicy::FIXED;
  size_t tau = 512;
  size_t tau_min = 16;
  size_t tau_max = size_t(1) << 17;
  double work = 16384;  // W: target edges per worker per round
  double growth = 2.0;  // G: growth-ratio threshold of the growth policy
  size_t deg = 0;       // degree threshold for local search; 0 = same as tau (original)
  bool log = false;
};
inline TauConfig tau_cfg;

// tau has three roles in the original code: local queue size, edge budget and
// the degree below which a vertex is searched locally (else its edges are
// expanded in parallel). -tau_deg decouples the third role from the other two.
inline size_t deg_threshold(size_t queue_size) {
  return tau_cfg.deg ? std::min(queue_size, tau_cfg.deg) : queue_size;
}

inline const char* tau_policy_name(TauPolicy p) {
  switch (p) {
    case TauPolicy::FIXED: return "fixed";
    case TauPolicy::AUTHORS: return "authors";
    case TauPolicy::PARALLEL: return "parallel";
    case TauPolicy::GROWTH: return "growth";
  }
  return "?";
}

inline bool parse_tau_policy(const char* s, TauPolicy& out) {
  if (!s || !strcmp(s, "fixed")) { out = TauPolicy::FIXED; return true; }
  if (!strcmp(s, "authors")) { out = TauPolicy::AUTHORS; return true; }
  if (!strcmp(s, "parallel")) { out = TauPolicy::PARALLEL; return true; }
  if (!strcmp(s, "growth")) { out = TauPolicy::GROWTH; return true; }
  return false;
}

inline size_t choose_tau(size_t n_front) {
  if (tau_cfg.policy == TauPolicy::FIXED) return tau_cfg.tau;
  double t = std::ceil(tau_cfg.work * parlay::num_workers() /
                       (double)std::max<size_t>(n_front, 1));
  size_t lo = tau_cfg.policy == TauPolicy::AUTHORS ? 1 : tau_cfg.tau_min;
  size_t hi = tau_cfg.policy == TauPolicy::AUTHORS ? tau_cfg.tau : tau_cfg.tau_max;
  if (t >= (double)hi) return hi;
  return std::max(lo, (size_t)t);
}

// One controller per reachability search. get() gives the tau for the coming
// round; update() is called after the round with the old and new frontier size.
struct TauController {
  size_t t;
  TauController()
      : t(std::min(std::max(tau_cfg.tau, tau_cfg.tau_min), tau_cfg.tau_max)) {}
  size_t get(size_t n_front) const {
    return tau_cfg.policy == TauPolicy::GROWTH ? t : choose_tau(n_front);
  }
  void update(size_t before, size_t after) {
    if (tau_cfg.policy != TauPolicy::GROWTH) return;
    if ((double)after <= tau_cfg.growth * (double)before)
      t = std::min(2 * t, tau_cfg.tau_max);
    else
      t = std::max(t / 2, tau_cfg.tau_min);
  }
};

// Per-round statistics (only collected with -tau_log), bucketed by
// floor(log2(frontier size)).
enum TauKind { SINGLE_SPARSE = 0, SINGLE_DENSE = 1, MULTI = 2, N_KINDS = 3 };

struct TauStats {
  static constexpr int B = 40;
  size_t rounds[N_KINDS][B] = {};
  double secs[N_KINDS][B] = {};
  double tau_sum[N_KINDS][B] = {};

  void reset() { *this = TauStats(); }
  void add(TauKind k, size_t n_front, size_t tau, double s) {
    int b = n_front ? 63 - __builtin_clzll((unsigned long long)n_front) : 0;
    if (b >= B) b = B - 1;
    rounds[k][b]++;
    secs[k][b] += s;
    tau_sum[k][b] += (double)tau;
  }
  void report(int repeat) const {
    static const char* names[N_KINDS] = {"single-sparse", "single-dense", "multi"};
    for (int k = 0; k < N_KINDS; k++) {
      size_t r = 0;
      double s = 0;
      for (int b = 0; b < B; b++) r += rounds[k][b], s += secs[k][b];
      if (!r) continue;
      printf("taulog %s: rounds/run %.1f, time/run %.4f s\n", names[k],
             (double)r / repeat, s / repeat);
      for (int b = 0; b < B; b++) {
        if (!rounds[k][b]) continue;
        printf("taulog   %s front 2^%-2d rounds/run %10.1f  time/run %9.4f  avg_tau %9.1f\n",
               names[k], b, (double)rounds[k][b] / repeat, secs[k][b] / repeat,
               tau_sum[k][b] / rounds[k][b]);
      }
    }
  }
};
inline TauStats tau_stats;

inline double tau_now() {
  return std::chrono::duration<double>(
             std::chrono::steady_clock::now().time_since_epoch()).count();
}
