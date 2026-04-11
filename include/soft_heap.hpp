#pragma once

#include <chrono>
#include <vector>

struct soft_node;

struct soft_heap {
	soft_node* first = nullptr;
	soft_node* min_root = nullptr;
	int size = 0;
	soft_heap() = default;
};

// Soft heap core API
void set_R(float eps = 0.1, int m = 3);
void insert(soft_heap& heap, int key);
int extract_min(soft_heap& heap, int& min_key);
int find_min(soft_heap& heap, int& min_key);
soft_heap meld_heaps(soft_heap& h1, soft_heap& h2);
int corrupted_count(const soft_heap& heap);
void print_heap(const soft_heap& heap);

// Utilities used by benchmarks
std::vector<int> generate_random_numbers(int n, int min_val = 0, int max_val = 100);
long long time_ms(std::chrono::steady_clock::time_point start,
				  std::chrono::steady_clock::time_point end);
long long run_soft_heap_scaling_trial(const std::vector<int>& data, int n);
long long run_priority_queue_scaling_trial(const std::vector<int>& data, int n);