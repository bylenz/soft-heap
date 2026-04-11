#pragma once

#include <vector>

struct MstLikeBenchmarkConfig {
    int components = 2048;
    int candidates_per_component = 128;
    int extracts_per_merge = 2;
    int inserts_per_merge = 2;
};

std::vector<std::vector<int>> build_initial_candidates(const MstLikeBenchmarkConfig& cfg, int seed);

long long run_binary_mst_like(const MstLikeBenchmarkConfig& cfg,
                              const std::vector<std::vector<int>>& initial,
                              int seed);

long long run_soft_mst_like(const MstLikeBenchmarkConfig& cfg,
                            const std::vector<std::vector<int>>& initial,
                            float epsilon,
                            int seed);

void benchmark_mst();
