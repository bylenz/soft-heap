#include "../include/mst.hpp"
#include "soft_heap.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <queue>
#include <random>

#include "../include/utils.hpp"

long long run_binary_mst_like(const MstLikeBenchmarkConfig& cfg,
                              const std::vector<std::vector<int>>& initial,
                              int seed) {
    using MinPQ = std::priority_queue<int, std::vector<int>, std::greater<int>>; //Equivalent to a binary min-heap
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

long long run_soft_mst_like(const MstLikeBenchmarkConfig& cfg,
                            const std::vector<std::vector<int>>& initial,
                            float epsilon,
                            int seed) {
    set_R(epsilon);

    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> random_weight(1, 1'000'000);

    std::vector<soft_heap> heaps(cfg.components);
    for (int component = 0; component < cfg.components; ++component) {
        for (int weight : initial[component]) {
            insert(heaps[component], weight);
        }
    }

    std::vector<int> active(cfg.components);
    for (int i = 0; i < cfg.components; ++i) {
        active[i] = i;
    }

    const auto start = std::chrono::steady_clock::now();
    while (active.size() > 1) {
        std::shuffle(active.begin(), active.end(), rng);

        std::vector<int> next_round;
        next_round.reserve((active.size() + 1) / 2);

        for (size_t i = 0; i + 1 < active.size(); i += 2) {
            int left_heap = active[i];
            int right_heap = active[i + 1];

            if (heaps[left_heap].size < heaps[right_heap].size) {
                std::swap(left_heap, right_heap);
            }

            heaps[left_heap] = meld_heaps(heaps[left_heap], heaps[right_heap]);
            heaps[right_heap] = soft_heap();

            int extracted = 0;
            for (int k = 0; k < cfg.extracts_per_merge; ++k) {
                extract_min(heaps[left_heap], extracted);
            }

            for (int k = 0; k < cfg.inserts_per_merge; ++k) {
                insert(heaps[left_heap], random_weight(rng));
            }

            next_round.push_back(left_heap);
        }

        if (active.size() % 2 == 1) {
            next_round.push_back(active.back());
        }
        active.swap(next_round);
    }

    const auto end = std::chrono::steady_clock::now();
    return time_ms(start, end);
}