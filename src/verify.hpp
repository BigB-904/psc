#pragma once
// Independent correctness check for SCC labels.
// Runs a sequential, iterative Kosaraju (no recursion, so no stack limits) and
// checks that the labels define exactly the same partition of the vertices.
// Label values do not have to match, only which vertices share a label.

#include <cstdio>
#include <utility>
#include <vector>

#include "graph.hpp"

inline std::vector<NodeId> kosaraju_scc(const Graph& g, size_t& n_scc) {
  const size_t n = g.n;
  std::vector<NodeId> order;
  order.reserve(n);
  std::vector<char> seen(n, 0);
  std::vector<std::pair<NodeId, EdgeId>> st;
  // Pass 1: DFS on G, record vertices in order of finishing time.
  for (size_t s = 0; s < n; s++) {
    if (seen[s]) continue;
    seen[s] = 1;
    st.push_back({(NodeId)s, g.offset[s]});
    while (!st.empty()) {
      size_t top = st.size() - 1;
      NodeId u = st[top].first;
      if (st[top].second < g.offset[u + 1]) {
        NodeId v = g.E[st[top].second++];
        if (!seen[v]) {
          seen[v] = 1;
          st.push_back({v, g.offset[v]});
        }
      } else {
        order.push_back(u);
        st.pop_back();
      }
    }
  }
  // Pass 2: on the transpose, in reverse finishing order; each tree is one SCC.
  std::vector<NodeId> comp(n, UINT_N_MAX);
  std::vector<NodeId> stack;
  NodeId c = 0;
  for (size_t i = n; i-- > 0;) {
    NodeId s = order[i];
    if (comp[s] != UINT_N_MAX) continue;
    comp[s] = c;
    stack.push_back(s);
    while (!stack.empty()) {
      NodeId u = stack.back();
      stack.pop_back();
      for (EdgeId j = g.in_offset[u]; j < g.in_offset[u + 1]; j++) {
        NodeId v = g.in_E[j];
        if (comp[v] == UINT_N_MAX) {
          comp[v] = c;
          stack.push_back(v);
        }
      }
    }
    c++;
  }
  n_scc = c;
  return comp;
}

// Returns true if `labels` (one per vertex) gives the same partition as Kosaraju.
template <class Seq>
bool verify_scc(const Graph& g, const Seq& labels) {
  size_t n_scc = 0;
  std::vector<NodeId> ref = kosaraju_scc(g, n_scc);
  const size_t n = g.n;
  size_t lmax = 0;
  for (size_t i = 0; i < n; i++) lmax = std::max<size_t>(lmax, labels[i]);
  if (lmax > 4 * n + 16) {
    printf("verify: FAILED (label %zu out of range, n = %zu)\n", lmax, n);
    return false;
  }
  // A bijection between label values and reference components <=> same partition.
  std::vector<long long> l2r(lmax + 1, -1), r2l(n_scc, -1);
  for (size_t i = 0; i < n; i++) {
    size_t a = labels[i], b = ref[i];
    if (l2r[a] == -1) l2r[a] = b;
    if (r2l[b] == -1) r2l[b] = a;
    if (l2r[a] != (long long)b || r2l[b] != (long long)a) {
      printf("verify: FAILED at vertex %zu (label %zu, reference component %zu)\n", i, a, b);
      return false;
    }
  }
  printf("verify: OK (%zu SCCs, partition identical to sequential Kosaraju)\n", n_scc);
  return true;
}
