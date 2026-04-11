#pragma once

#include <chrono>

#include <vector>
#include <random>
#include "mst.hpp"

inline long long time_ms(std::chrono::steady_clock::time_point start,
                        std::chrono::steady_clock::time_point end) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}

inline std::vector<int> generate_random_numbers(int n, int min_val, int max_val, int seed = 42) {
    std::vector<int> values(n);
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> dist(min_val, max_val);

    for (int i = 0; i < n; ++i) {
        values[i] = dist(rng);
    }

    return values;
}

inline std::vector<std::vector<int>> build_initial_candidates(const MstLikeBenchmarkConfig& cfg, int seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> weight_dist(1, 1'000'000);
    std::vector<std::vector<int>> initial(cfg.components);
    for (int c = 0; c < cfg.components; ++c) {
        initial[c].reserve(cfg.candidates_per_component);
        for (int i = 0; i < cfg.candidates_per_component; ++i) initial[c].push_back(weight_dist(rng));
    }
    return initial;
}
