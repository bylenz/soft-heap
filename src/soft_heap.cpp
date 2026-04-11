#include "soft_heap.hpp"
#include "mst.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <iostream>
#include <list>
#include <queue>
#include <random>

int g_soft_heap_rank_parameter = 1;

struct soft_node {
    int rank = 0;
    int corrupted_key = 0;
    soft_node* left = nullptr;
    soft_node* right = nullptr;
    soft_node* prev = nullptr;
    soft_node* next = nullptr;
    std::list<int> elements;

    explicit soft_node(int key) : corrupted_key(key) {
        elements.push_back(key);
    }

    soft_node() = default;
};

void sift(soft_node* node) {
    if (!node) {
        return;
    }

    node->elements.clear();
    node->corrupted_key = INT_MAX;

    if (!node->left && !node->right) {
        return;
    }

    const unsigned int capacity = (node->rank <= g_soft_heap_rank_parameter)
        ? 1u
        : (1u << (node->rank - g_soft_heap_rank_parameter));

    while (node->elements.size() < capacity && (node->left || node->right)) {
        if (!node->left || (node->right && node->right->corrupted_key < node->left->corrupted_key)) {
            std::swap(node->left, node->right);
        }

        node->elements.splice(node->elements.end(), node->left->elements);
        node->corrupted_key = node->left->corrupted_key;

        if (!node->left->left && !node->left->right) {
            soft_node* old_left = node->left;
            node->left = node->right;
            node->right = nullptr;
            delete old_left;
        } else {
            sift(node->left);
        }
    }
}

soft_node* meld_trees(soft_node* tree_a, soft_node* tree_b) {
    if (!tree_a) {
        return tree_b;
    }
    if (!tree_b) {
        return tree_a;
    }
    if (tree_a->rank != tree_b->rank) {
        return nullptr;
    }

    soft_node* merged = new soft_node();
    merged->rank = tree_a->rank + 1;
    merged->left = tree_a;
    merged->right = tree_b;
    sift(merged);
    return merged;
}

soft_node* find_min_root_node(const soft_heap& heap) {
    soft_node* best = nullptr;
    soft_node* current = heap.first;

    while (current) {
        if (!best || current->corrupted_key < best->corrupted_key) {
            best = current;
        }
        current = current->next;
    }

    return best;
}

int count_corrupted_in_tree(soft_node* node) {
    if (!node) {
        return 0;
    }

    const int local_count = node->elements.empty()
        ? 0
        : static_cast<int>(node->elements.size()) - 1;

    return local_count
        + count_corrupted_in_tree(node->left)
        + count_corrupted_in_tree(node->right);
}

void print_tree(const soft_node* tree, int indent = 0, int max_depth = 5) {
    if (!tree) {
        return;
    }

    if (indent > max_depth) {
        for (int i = 0; i < indent; ++i) {
            std::cout << "  ";
        }
        std::cout << "...\n";
        return;
    }

    for (int i = 0; i < indent; ++i) {
        std::cout << "  ";
    }
    std::cout << "CKey: " << tree->corrupted_key << ", rank: " << tree->rank << ", elements: ";
    for (int value : tree->elements) {
        std::cout << value << " ";
    }
    std::cout << "\n";

    print_tree(tree->left, indent + 1, max_depth);
    print_tree(tree->right, indent + 1, max_depth);
}

void set_R(float eps, int m) {
    g_soft_heap_rank_parameter = m + 2 * static_cast<int>(std::ceil(std::log2(1.0f / eps)));
}

soft_heap meld_heaps(soft_heap& first_heap, soft_heap& second_heap) {
    if (first_heap.size == 0) {
        return second_heap;
    }
    if (second_heap.size == 0) {
        return first_heap;
    }

    soft_heap result;
    result.size = first_heap.size + second_heap.size;

    soft_node* iter_a = first_heap.first;
    soft_node* iter_b = second_heap.first;
    soft_node* carry = nullptr;
    soft_node* tail = nullptr;

    auto append_tree = [&](soft_node* node) {
        node->prev = nullptr;
        node->next = nullptr;

        if (!result.first) {
            result.first = node;
            tail = node;
        } else {
            node->prev = tail;
            tail->next = node;
            tail = node;
        }
    };

    while (iter_a || iter_b || carry) {
        soft_node* tree_a = iter_a;
        soft_node* tree_b = iter_b;

        soft_node* next_a = iter_a ? iter_a->next : nullptr;
        soft_node* next_b = iter_b ? iter_b->next : nullptr;

        const int rank_a = tree_a ? tree_a->rank : INT_MAX;
        const int rank_b = tree_b ? tree_b->rank : INT_MAX;
        const int rank_carry = carry ? carry->rank : INT_MAX;

        const int min_rank = std::min({rank_a, rank_b, rank_carry});

        soft_node* candidate_a = (rank_a == min_rank) ? tree_a : nullptr;
        soft_node* candidate_b = (rank_b == min_rank) ? tree_b : nullptr;
        soft_node* candidate_c = (rank_carry == min_rank) ? carry : nullptr;

        const int count = (candidate_a != nullptr) + (candidate_b != nullptr) + (candidate_c != nullptr);

        if (count == 1) {
            soft_node* selected = candidate_a ? candidate_a : (candidate_b ? candidate_b : candidate_c);
            append_tree(selected);
            carry = nullptr;
        } else if (count == 2) {
            if (!candidate_a) {
                carry = meld_trees(candidate_b, candidate_c);
            } else if (!candidate_b) {
                carry = meld_trees(candidate_a, candidate_c);
            } else {
                carry = meld_trees(candidate_a, candidate_b);
            }
        } else {
            append_tree(carry);
            carry = meld_trees(candidate_a, candidate_b);
        }

        iter_a = (rank_a == min_rank) ? next_a : iter_a;
        iter_b = (rank_b == min_rank) ? next_b : iter_b;
    }

    result.min_root = find_min_root_node(result);
    return result;
}

void insert(soft_heap& heap, int key) {
    soft_node* node = new soft_node(key);

    soft_heap single_node_heap;
    single_node_heap.first = node;
    single_node_heap.min_root = node;
    single_node_heap.size = 1;

    heap = meld_heaps(heap, single_node_heap);
}

int extract_min(soft_heap& heap, int& min_key) {
    if (!heap.first || heap.size == 0) {
        return -1;
    }

    soft_node* min_tree = heap.min_root;
    min_key = min_tree->elements.front();
    min_tree->elements.pop_front();
    heap.size--;

    if (min_tree->elements.empty()) {
        sift(min_tree);

        if (min_tree->elements.empty()) {
            if (min_tree->prev) {
                min_tree->prev->next = min_tree->next;
            }
            if (min_tree->next) {
                min_tree->next->prev = min_tree->prev;
            }
            if (heap.first == min_tree) {
                heap.first = min_tree->next;
            }

            soft_node* left_child = min_tree->left;
            soft_node* right_child = min_tree->right;
            delete min_tree;

            auto reinsert_child = [&](soft_node* child) {
                if (!child) {
                    return;
                }
                soft_heap child_heap;
                child_heap.first = child;
                child_heap.min_root = find_min_root_node(child_heap);
                heap = meld_heaps(heap, child_heap);
            };

            reinsert_child(left_child);
            reinsert_child(right_child);
        }
    }

    heap.min_root = find_min_root_node(heap);
    return 0;
}

int find_min(soft_heap& heap, int& min_key) {
    if (!heap.first || heap.size == 0 || !heap.min_root || heap.min_root->elements.empty()) {
        return -1;
    }

    min_key = heap.min_root->elements.front();
    return 0;
}

int corrupted_count(const soft_heap& heap) {
    int total = 0;
    soft_node* current = heap.first;

    while (current) {
        total += count_corrupted_in_tree(current);
        current = current->next;
    }

    return total;
}

void print_heap(const soft_heap& heap) {
    std::cout << "Soft Heap (size: " << heap.size << ")\n";

    constexpr int kMaxTreesToPrint = 128;
    int printed = 0;
    soft_node* current = heap.first;

    while (current) {
        print_tree(current);
        std::cout << "-----------------\n";
        current = current->next;
        printed++;

        if (printed >= kMaxTreesToPrint) {
            std::cout << "Reached print limit\n";
            break;
        }
    }
}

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
