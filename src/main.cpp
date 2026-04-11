#include "../include/soft_heap.hpp"
#include "../include/binary_heap.hpp"
#include "../include/graph.hpp"
#include "../include/mst.hpp"

#include <iostream>
#include <iomanip>
#include <algorithm>
#include <queue>
#include <random>


std::vector<int> generate_random_numbers(int n, int min_val, int max_val) {
    std::vector<int> values(n);
    std::mt19937 rng(static_cast<unsigned>(std::random_device{}()));
    std::uniform_int_distribution<int> dist(min_val, max_val);

    for (int i = 0; i < n; ++i) {
        values[i] = dist(rng);
    }

    return values;
}

long long time_ms(std::chrono::steady_clock::time_point start,
                  std::chrono::steady_clock::time_point end) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}


std::vector<std::vector<int>> build_initial_candidates(const MstLikeBenchmarkConfig& cfg, int seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> weight_dist(1, 1'000'000);
    std::vector<std::vector<int>> initial(cfg.components);
    for (int c = 0; c < cfg.components; ++c) {
        initial[c].reserve(cfg.candidates_per_component);
        for (int i = 0; i < cfg.candidates_per_component; ++i) initial[c].push_back(weight_dist(rng));
    }
    return initial;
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

long long run_soft_heap_scaling_trial(const std::vector<int>& data, int n) {
    soft_heap heap;
    const auto start = std::chrono::steady_clock::now();

    for (int i = 0; i < n; ++i) {
        insert(heap, data[i]);
    }

    int extracted = 0;
    while (heap.size > 0) {
        extract_min(heap, extracted);
    }

    const auto end = std::chrono::steady_clock::now();
    return time_ms(start, end);
}

long long run_priority_queue_scaling_trial(const std::vector<int>& data, int n) {
    std::priority_queue<int, std::vector<int>, std::greater<int>> min_queue;

    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) {
        min_queue.push(data[i]);
    }
    const auto end = std::chrono::steady_clock::now();

    return time_ms(start, end);
}

void benchmark_mst() {
    const MstLikeBenchmarkConfig cfg;
    const auto initial = build_initial_candidates(cfg, 20260410);

    std::cout << "\nMST-like Benchmark (meld-heavy frontier updates)\n";
    std::cout << "components=" << cfg.components
              << ", candidates/component=" << cfg.candidates_per_component
              << ", extracts/merge=" << cfg.extracts_per_merge
              << ", inserts/merge=" << cfg.inserts_per_merge << "\n";

    const int benchmark_seed = 777;
    const long long binary_ms = run_binary_mst_like(cfg, initial, benchmark_seed);
    std::cout << "binary_heap baseline=" << binary_ms << " ms\n";

    const std::vector<float> epsilons = {0.05f, 0.10f, 0.20f, 0.30f, 0.50f};
    long long first_soft_ms = -1;

    std::cout << std::fixed << std::setprecision(2);
    for (float eps : epsilons) {
        const long long soft_ms = run_soft_mst_like(cfg, initial, eps, benchmark_seed);
        if (first_soft_ms < 0) first_soft_ms = soft_ms;

        const float vs_binary = binary_ms > 0
            ? 100.0f * (static_cast<float>(binary_ms - soft_ms) / static_cast<float>(binary_ms))
            : 0.0f;
        const float gain_vs_eps005 = first_soft_ms > 0
            ? 100.0f * (static_cast<float>(first_soft_ms - soft_ms) / static_cast<float>(first_soft_ms))
            : 0.0f;

        std::cout << "epsilon=" << eps
                  << " | soft_heap=" << soft_ms << " ms"
                  << " | gain_vs_binary=" << vs_binary << "%"
                  << " | gain_vs_eps0.05=" << gain_vs_eps005 << "%"
                  << "\n";
    }
}

void benchmark_scaling() {
    std::cout << "-----------------\n";
    std::cout << "Benchmark (build only, same data prefixes)\n";

    const std::vector<int> sizes = {10000, 50000, 100000, 500000, 1000000};
    const int max_n = sizes.back();
    std::mt19937 rng(123456);
    std::uniform_int_distribution<int> dist(-2048 * 10, 2048 * 10);
    std::vector<int> data; data.reserve(max_n);
    for (int i = 0; i < max_n; ++i) data.push_back(dist(rng));

    std::cout << std::fixed << std::setprecision(2);
    for (int n : sizes) {
        const long long soft_ms = run_soft_heap_scaling_trial(data, n);
        const long long pq_ms = run_priority_queue_scaling_trial(data, n);
        std::cout << "n=" << n
                  << " | soft_heap=" << soft_ms << " ms"
                  << " | priority_queue=" << pq_ms << " ms"
                  << std::endl;
    }
}

void test_epsilon_vs_error_count() {
    std::cout << "\nTesting epsilon vs error count\n";
    std::cout << "-----------------------------------\n";

    const std::vector<float> epsilons = {0.1f, 0.2f, 0.3f,0.4f, 0.5f};
    const std::vector<int> sizes = {10000, 100000, 1000000};

    std::mt19937 rng(123456);
    std::uniform_int_distribution<int> dist(-10000000, 10000000);

    for (float epsilon : epsilons) {
        set_R(epsilon);
        std::cout << "Epsilon: " << epsilon << "\n";

        for (int size : sizes) {
            std::vector<int> data(size);
            for (int& num : data) num = dist(rng);

            soft_heap heap;
            for (int num : data) insert(heap, num);

            int corrupted = corrupted_count(heap);
            float corrupted_percentage = (corrupted / (float)size) * 100.0f;

            std::cout << "  Size: " << size
                      << " | Corrupted count: " << corrupted
                      << " | Corrupted %: " << corrupted_percentage << "%\n";
        }

        std::cout << "-----------------------------------\n";
    }
}

void run_demo_showcase() {
    std::cout << "Demo with small sequence:" << std::endl;
    std::vector<int> demo_values = generate_random_numbers(1024, -1024, 1024);
    soft_heap heap;
    std::priority_queue<int, std::vector<int>, std::greater<int>> pq;

    std::cout << "Demo insert sequence: ";
    for (int v : demo_values) { std::cout << v << " "; insert(heap, v); pq.push(v); }
    std::cout << std::endl;

    std::cout << "Soft heap after demo inserts:" << std::endl;
    print_heap(heap);
    std::cout << "Corrupted count: " << corrupted_count(heap) << std::endl;

    int heap_min = 0;
    if (find_min(heap, heap_min) == 0) {
        std::cout << "Find min: soft_heap=" << heap_min << ", std::priority_queue=" << pq.top() << std::endl;
    }

    std::cout << "Extracting 5 elements (soft heap vs priority_queue):" << std::endl;
    for (int i = 0; i < 5; ++i) {
        int soft_val = 0;
        if (extract_min(heap, soft_val) == 0 && !pq.empty()) {
            int pq_val = pq.top(); pq.pop();
            std::cout << "  soft_heap=" << soft_val << ", pq=" << pq_val << std::endl;
        }
    }
}

int main() {
    const float epsilon = 0.5f;
    set_R(epsilon);
    std::cout << "PARAM R: (epsilon=" << epsilon << ")" << std::endl;
    std::cout << "Testing Soft Heap Implementation" << std::endl;
    std::cout << "-----------------" << std::endl;
    run_demo_showcase();
    benchmark_scaling();
    test_epsilon_vs_error_count();
    benchmark_mst();
    return 0;
}
