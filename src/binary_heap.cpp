#include "binary_heap.hpp"
#include "mst.hpp"

#include <queue>
#include <random>
#include <algorithm>
#include <chrono>

void SimpleBinaryHeap::heapify_up(int idx) {
    while (idx > 0) {
        int parent = (idx - 1) / 2;
        if (heap[idx].weight < heap[parent].weight) {
            std::swap(heap[idx], heap[parent]);
            idx = parent;
        } else break;
    }
}

void SimpleBinaryHeap::heapify_down(int idx) {
    int smallest = idx;
    int left = 2 * idx + 1;
    int right = 2 * idx + 2;

    if (left < (int)heap.size() && heap[left].weight < heap[smallest].weight)
        smallest = left;
    if (right < (int)heap.size() && heap[right].weight < heap[smallest].weight)
        smallest = right;

    if (smallest != idx) {
        std::swap(heap[idx], heap[smallest]);
        heapify_down(smallest);
    }
}

void SimpleBinaryHeap::push(int w, int id) {
    heap.push_back({w, id});
    heapify_up((int)heap.size() - 1);
}

BinaryNode SimpleBinaryHeap::pop() {
    if (heap.empty()) throw std::runtime_error("Heap vacío");
    BinaryNode root = heap[0];
    heap[0] = heap.back(); heap.pop_back();
    if (!heap.empty()) heapify_down(0);
    return root;
}

bool SimpleBinaryHeap::empty() const { return heap.empty(); }

// Prim using the simple binary heap
long long prim_binary_simple(const Graph& g) {
    int n = (int)g.size();
    SimpleBinaryHeap bh;
    std::vector<bool> vis(n, false);
    long long total_weight = 0;
    bh.push(0, 0);
    while (!bh.empty()) {
        BinaryNode cur = bh.pop();
        int u = cur.node_id; int w = cur.weight;
        if (vis[u]) continue;
        vis[u] = true; total_weight += w;
        for (auto& e : g[u]) if (!vis[e.to]) bh.push(e.weight, e.to);
    }
    return total_weight;
}

long long run_binary_mst_like(const MstLikeBenchmarkConfig& cfg,
                              const std::vector<std::vector<int>>& initial,
                              int seed) {
    using MinPQ = std::priority_queue<int, std::vector<int>, std::greater<int>>;
    std::uniform_int_distribution<int> weight_dist(1, 1'000'000);
    std::mt19937 rng(seed);

    std::vector<MinPQ> heaps(cfg.components);
    std::vector<int> heap_sizes(cfg.components, 0);
    for (int c = 0; c < cfg.components; ++c) {
        for (int w : initial[c]) heaps[c].push(w);
        heap_sizes[c] = cfg.candidates_per_component;
    }

    std::vector<int> active(cfg.components);
    for (int i = 0; i < cfg.components; ++i) active[i] = i;

    auto t0 = std::chrono::steady_clock::now();
    while (active.size() > 1) {
        std::shuffle(active.begin(), active.end(), rng);
        std::vector<int> next; next.reserve((active.size()+1)/2);
        for (size_t i = 0; i + 1 < active.size(); i += 2) {
            int a = active[i]; int b = active[i+1];
            if (heap_sizes[a] < heap_sizes[b]) std::swap(a,b);
            while (!heaps[b].empty()) { heaps[a].push(heaps[b].top()); heaps[b].pop(); }
            heap_sizes[a] += heap_sizes[b]; heap_sizes[b] = 0;
            for (int k=0;k<cfg.extracts_per_merge;++k) if (!heaps[a].empty()) { heaps[a].pop(); heap_sizes[a]--; }
            for (int k=0;k<cfg.inserts_per_merge;++k) { heaps[a].push(weight_dist(rng)); heap_sizes[a]++; }
            next.push_back(a);
        }
        if (active.size()%2==1) next.push_back(active.back());
        active.swap(next);
    }
    auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
}
