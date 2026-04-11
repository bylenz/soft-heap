#pragma once

#include <vector>
#include <stdexcept>
#include "graph.hpp"

struct BinaryNode {
    int weight;
    int node_id;
};

class SimpleBinaryHeap {
private:
    std::vector<BinaryNode> heap;
    void heapify_up(int idx);
    void heapify_down(int idx);
public:
    void push(int w, int id);
    BinaryNode pop();
    bool empty() const;
};

long long prim_binary_simple(const Graph& g);
