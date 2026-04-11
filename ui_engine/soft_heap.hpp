#pragma once

#include <list>

// Soft heap node. A single node can store multiple keys in `elements`.
struct soft_node
{
    int rank = 0;
    int ckey = 0;
    soft_node *left = nullptr;
    soft_node *right = nullptr;
    soft_node *prev = nullptr;
    soft_node *next = nullptr;
    std::list<int> elements;

    explicit soft_node(int key);
    soft_node() = default;
};

struct soft_heap
{
    soft_node *first = nullptr;
    soft_node *min_root = nullptr;
    int size = 0;

    soft_heap() = default;
};

int set_R(float eps = 0.1f, int m = 5);
int get_R();
void sift(soft_node *node);
soft_node *meld_trees(soft_node *t1, soft_node *t2);
soft_node *find_min_root(const soft_heap &heap);
soft_heap meld_heaps(soft_heap &h1, soft_heap &h2);

void insert(soft_heap &heap, int key);
int extract_min(soft_heap &heap, int &min_key);
int find_min(soft_heap &heap, int &min_key);
int corrupted_count(const soft_heap &heap);

void clear_tree(soft_node *node);
void clear_heap(soft_heap &heap);
