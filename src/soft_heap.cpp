#include "soft_heap.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <iostream>
#include <list>
#include <queue>
#include <random>

// Soft heap implementation based on Kaplan - Zwick 2009

static int R = 1;

struct soft_node {
    int rank = 0;
    int ckey = 0;
    soft_node* left = nullptr;
    soft_node* right = nullptr;
    soft_node* prev = nullptr;
    soft_node* next = nullptr;
    std::list<int> elements;

    explicit soft_node(int key) : ckey(key) {
        elements.push_back(key);
    }

    soft_node() = default;
};

void sift(soft_node* node) {
    if (!node) {
        return;
    }

    node->elements.clear();
    node->ckey = INT_MAX;

    if (!node->left && !node->right) {
        return;
    }

    const unsigned int capacity = (node->rank < R)
        ? 1u
        : (1u << (node->rank - R + 1));

    while (node->elements.size() < capacity && (node->left || node->right)) {
        if (!node->left || (node->right && node->right->ckey < node->left->ckey)) {
            std::swap(node->left, node->right);
        }

        node->elements.splice(node->elements.end(), node->left->elements);
        node->ckey = node->left->ckey;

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
        if (!best || current->ckey < best->ckey) {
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
    std::cout << "CKey: " << tree->ckey << ", rank: " << tree->rank << ", elements: ";
    for (int value : tree->elements) {
        std::cout << value << " ";
    }
    std::cout << "\n";

    print_tree(tree->left, indent + 1, max_depth);
    print_tree(tree->right, indent + 1, max_depth);
}

void set_R(float eps, int m) {
    R = m + static_cast<int>(std::ceil(std::log2(1.0f / eps)));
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

void clear_tree(soft_node* node) {
    if (!node)
        return;
    clear_tree(node->left);
    clear_tree(node->right);
    delete node;
}

void clear_heap(soft_node* heap_first) {
    soft_node* current = heap_first;
    while (current) {
        soft_node* next = current->next;
        current->prev = nullptr;
        current->next = nullptr;
        clear_tree(current);
        current = next;
    }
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

