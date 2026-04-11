#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <list>
#include <queue>
#include <random>
#include <stdexcept>
#include <vector>

// SOFT HEAP IMPLEMENTATION BASED ON THE NEW SOFT HEAP PROPOSED BY Kaplan-Tarjan-Zwick (KTZ). 2000, and REVISION Kaplan and Tarjan 2008
static int R = 1;

struct soft_node{
    int rank = 0; //height of node from the bottom
    int ckey = 0; //corrupted key
    soft_node *left, *right; // internal tree structure
    soft_node *prev, *next;    //pointer to the next tree in the heap
    std::list<int> elements;

    soft_node(int key){
        this->ckey = key;
        this->rank = 0;
        this->next = nullptr;
        this->prev = nullptr;
        this->left = nullptr;
        this->right = nullptr;
        this->elements.push_back(key);
    }
    soft_node() = default;
};

void sift(soft_node* node) {
    if (!node) return;
    node->elements.clear();
    node->ckey = INT_MAX;   //Updated later


    if (!node->left && !node->right) {
        return;
    }

    unsigned int max_capacity = (node->rank) <= R ? 1 : (1 << (node->rank - R));

    while (node->elements.size() < max_capacity && (node->left || node->right)) {
        //If no left node or the left node is smaller than the right, swap them to ensure we always steal from the left
        if (!node->left || (node->right && node->right->ckey < node->left->ckey)) {
            std::swap(node->left, node->right);
        }

        node->elements.splice(node->elements.end(), node->left->elements);  //fast merge of the elements of the left child into the current node
        node->ckey = node->left->ckey;  //get the new ckey from the left child since we stole all its elements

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

// MELD OPERATION
soft_node* meld_trees(soft_node* t1, soft_node* t2, bool invert = false){
    if (!t2)
        return t1;
    if (!t1)
        return t2;

    if (t1->rank != t2->rank){  //check degree
        return nullptr; //Do nothing
    }

    soft_node* n_t = new soft_node();
    n_t->rank = t1->rank + 1;
    n_t->left = t1;
    n_t->right = t2;

    sift(n_t);
    return n_t;
}

// A soft heap is a collection of soft trees that satisfies the following properties:
// Each soft tree in the heap is min-heap ordered: the key of a node
// is greater than or equal to the key of its parent.
// and the number of corrupted keys is at most epsilon * n, where n is the total number of keys in the heap.

struct soft_heap{
    soft_node* first = nullptr;
    soft_node* min_root = nullptr;
    int size = 0;

    soft_heap() = default;
};

soft_node* find_min_root(const soft_heap& heap){
    soft_node* max_node = nullptr;
    soft_node* current = heap.first;
    while (current){
        if (!max_node || current->ckey < max_node->ckey){
            max_node = current;
        }
        current = current->next;
    }
    return max_node;
}

soft_heap meld_heaps(soft_heap& h1, soft_heap& h2) {
    if (h1.size == 0) return h2;
    if (h2.size == 0) return h1;

    soft_heap new_heap;
    new_heap.size = h1.size + h2.size;

    soft_node* it1 = h1.first;
    soft_node* it2 = h2.first;
    soft_node* carry = nullptr;
    soft_node* tail = nullptr;

    auto append_to_result = [&](soft_node* node) {
            node->prev = nullptr;
            node->next = nullptr; // Desconectamos el nodo de su lista antigua por seguridad
            if (new_heap.first == nullptr) {
                new_heap.first = node; // Si es el primero, first y tail apuntan a él
                tail = node;
            } else {
                node->prev = tail;     // Enlazamos el nuevo nodo con el último
                tail->next = node;     // Lo enlazamos al final de la cadena
                tail = node;           // Actualizamos quién es el último
            }
        };

    while (it1 != nullptr || it2 != nullptr || carry != nullptr) {
        soft_node* t1 = it1;
        soft_node* t2 = it2;
        soft_node* next1 = it1 ? it1->next : nullptr;
        soft_node* next2 = it2 ? it2->next : nullptr;

        //get the degree of the current trees and the carry
        int d1 = t1 ? t1->rank : INT_MAX;
        int d2 = t2 ? t2->rank : INT_MAX;
        int dc = carry ? carry->rank : INT_MAX;

        //obtain the minimum degree among the current trees and the carry
        int min_degree = std::min({d1, d2, dc});

        //get the trees with the minimum degree
        soft_node* a = (d1 == min_degree) ? t1 : nullptr;
        soft_node* b = (d2 == min_degree) ? t2 : nullptr;
        soft_node* c = (dc == min_degree) ? carry : nullptr;

        int count = (a != nullptr) + (b != nullptr) + (c != nullptr); //number of trees with the minimum degree

        if (count == 1) {
            //only one tree has the minium degree
            soft_node* tree_to_add = a ? a : (b ? b : c);
            append_to_result(tree_to_add);
            carry = nullptr; //No carry
        }
        else if (count == 2) {
            //two trees have the minimum degree, we need to meld them and carry the result
            if (!a)
                carry = meld_trees(b, c);
            else if (!b)
                carry = meld_trees(a, c);
            else
                carry = meld_trees(a, b);
        }
        else {
            //all have the same degree
            append_to_result(carry);    //add the carry to the new heap
            carry = meld_trees(a, b); //make the new carry the result of melding a and b
        }
        
        //if worked on the iterator, advance it 
        it1 = (d1 == min_degree) ? next1 : it1;
        it2 = (d2 == min_degree) ? next2 : it2;
    }

    new_heap.min_root = find_min_root(new_heap);
    return new_heap;
}

void insert(soft_heap& heap, int key) {
    soft_node* new_node = new soft_node(key);
    soft_heap temp_heap;
    temp_heap.first = new_node;
    temp_heap.size = 1;
    temp_heap.min_root = new_node;
    heap = meld_heaps(heap, temp_heap);
}

int extract_min(soft_heap& heap, int& min_key) {
    if (!heap.first || heap.size == 0) return -1;

    soft_node* min_tree = heap.min_root;

    min_key = min_tree->elements.front();
    min_tree->elements.pop_front();
    heap.size--;

    if (min_tree->elements.empty()) {
        sift(min_tree);
        if (min_tree->elements.empty()) {   // if still empty
            
            // a) Desconectar de la lista doblemente enlazada (O(1))
            if (min_tree->prev) min_tree->prev->next = min_tree->next;
            if (min_tree->next) min_tree->next->prev = min_tree->prev;
            if (heap.first == min_tree) heap.first = min_tree->next;

            soft_node* left_child = min_tree->left;
            soft_node* right_child = min_tree->right;

            delete min_tree; 

            auto reinsert_orphans = [&](soft_node* child) {
                if (child) {
                    soft_heap temp_h;   // defaults size to 0 and first to nullptr
                    temp_h.first = child;
                    temp_h.min_root = find_min_root(temp_h);
                    heap = meld_heaps(heap, temp_h);
                }
            };

            reinsert_orphans(left_child);
            reinsert_orphans(right_child);
        }
    }

    heap.min_root = find_min_root(heap);
    return 0; // Success
}

int find_min(soft_heap& heap, int& min_key) {
    if (!heap.first || heap.size == 0) return -1;
    if (!heap.min_root->elements.empty()) {
        min_key = heap.min_root->elements.front(); // Obtener el mínimo real
        return 0; // Success
    }
    return -1; // Error si no hay elementos
}

// Generate random numbers for testing
std::vector<int> generate_random_numbers(int n, int min_val = 0, int max_val = 100) {
    std::vector<int> numbers(n);
    for (int& num : numbers) {
        num = min_val + rand() % (max_val - min_val + 1);
    }
    return numbers;
}

// Utilities for printing and testing
void print_tree(soft_node* tree, int indent = 0, int max_depth = 5) {
    if (!tree) return;
    if (indent > max_depth) {
        for (int i = 0; i < indent; ++i) std::cout << "  ";
        std::cout << "..." << std::endl;
        return;
    }
    for (int i = 0; i < indent; ++i) std::cout << "  ";
    std::cout << "CKey: " << tree->ckey << ", rank: " << tree->rank << ", elements: ";
    for (int elem : tree->elements) std::cout << elem << " ";
    std::cout << std::endl;
    print_tree(tree->left, indent + 1);
    print_tree(tree->right, indent + 1);
}

void print_heap(const soft_heap& heap){
    const int MAX_ITER = 128; // Limit the number of trees printed for large heaps
    int cnt = 0;
    std::cout << "Soft Heap (size: " << heap.size << ")" << std::endl;
    soft_node* current = heap.first;

    while (current){
        print_tree(current);
        std::cout << "-----------------" << std::endl;
        current = current->next;
        cnt++;
        if (cnt >= MAX_ITER) {
            std::cout << "Reached maximum print limit of " << MAX_ITER << " trees. Stopping print." << std::endl;
            break;
        }
    }
}

int find_total_corrupted(soft_node* node) {
    if (!node) return 0;
    int count = node->elements.empty() ? 0 : static_cast<int>(node->elements.size()) - 1;
    count += find_total_corrupted(node->left);
    count += find_total_corrupted(node->right);
    return count;
}

int corrupted_count(const soft_heap& heap) {
    int total = 0;
    soft_node* current = heap.first;
    while (current) {
        total += find_total_corrupted(current);
        current = current->next;
    }
    return total;
}


void set_R(float eps = 0.1, int m = 3) {
    R = m + 2 * static_cast<int>(ceilf(log2(1.0f / eps)));
}

long long time_ms(std::chrono::steady_clock::time_point start,
                  std::chrono::steady_clock::time_point end) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
}

// --- MST LOGIC ---
struct Edge { int to, weight; };
typedef std::vector<std::vector<Edge>> Graph;

struct BinaryNode {
    int weight;
    int node_id;

    bool operator>(const BinaryNode& other) const {
        return weight > other.weight;
    }
};

class SimpleBinaryHeap {
private:
    std::vector<BinaryNode> heap;

    void heapify_up(int idx) {
        while (idx > 0) {
            int parent = (idx - 1) / 2;
            if (heap[idx].weight < heap[parent].weight) {
                std::swap(heap[idx], heap[parent]);
                idx = parent;
            } else break;
        }
    }

    void heapify_down(int idx) {
        int smallest = idx;
        int left = 2 * idx + 1;
        int right = 2 * idx + 2;

        if (left < heap.size() && heap[left].weight < heap[smallest].weight)
            smallest = left;
        if (right < heap.size() && heap[right].weight < heap[smallest].weight)
            smallest = right;

        if (smallest != idx) {
            std::swap(heap[idx], heap[smallest]);
            heapify_down(smallest);
        }
    }

public:
    void push(int w, int id) {
        heap.push_back({w, id});
        heapify_up(heap.size() - 1);
    }

    BinaryNode pop() {
        if (heap.empty()) throw std::runtime_error("Heap vacío");
        BinaryNode root = heap[0];
        heap[0] = heap.back();
        heap.pop_back();
        if (!heap.empty()) heapify_down(0);
        return root;
    }

    bool empty() const { return heap.empty(); }
};

// --- PRIM USANDO EL BINARY HEAP SIMPLE ---
long long prim_binary_simple(const Graph& g) {
    int n = g.size();
    SimpleBinaryHeap bh;
    std::vector<bool> vis(n, false);
    long long total_weight = 0;

    // Empezamos por el nodo 0
    bh.push(0, 0);

    while (!bh.empty()) {
        BinaryNode current = bh.pop();
        int u = current.node_id;
        int w = current.weight;

        if (vis[u]) continue;
        vis[u] = true;
        total_weight += w;

        for (auto& e : g[u]) {
            if (!vis[e.to]) {
                bh.push(e.weight, e.to);
            }
        }
    }
    return total_weight;
}

long long prim_soft(const Graph& g, float eps) {
    int n = g.size(); set_R(eps);
    soft_heap sh; std::vector<bool> vis(n, false);
    std::vector<int> min_w(n, INT_MAX);
    long long weight = 0;
    min_w[0] = 0; insert(sh, 0);
    while (sh.size > 0) {
        int w_val; if (extract_min(sh, w_val) != 0) break;
        int u = -1;
        for(int i=0; i<n; ++i) if(!vis[i] && min_w[i] <= w_val) { u = i; break; }
        if (u == -1 || vis[u]) continue;
        vis[u] = true; weight += w_val;
        for (auto& e : g[u]) if (!vis[e.to] && e.weight < min_w[e.to]) {
            min_w[e.to] = e.weight; insert(sh, e.weight);
        }
    }
    return weight;
}


struct MstLikeBenchmarkConfig {
    int components = 2048;
    int candidates_per_component = 128;
    int extracts_per_merge = 2;
    int inserts_per_merge = 2;
};

std::vector<std::vector<int>> build_initial_candidates(const MstLikeBenchmarkConfig& cfg, int seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> weight_dist(1, 1'000'000);
    std::vector<std::vector<int>> initial(cfg.components);

    for (int c = 0; c < cfg.components; ++c) {
        initial[c].reserve(cfg.candidates_per_component);
        for (int i = 0; i < cfg.candidates_per_component; ++i) {
            initial[c].push_back(weight_dist(rng));
        }
    }
    return initial;
}

long long run_binary_mst_like(const MstLikeBenchmarkConfig& cfg,
                              const std::vector<std::vector<int>>& initial,
                              int seed) {
    using MinPQ = std::priority_queue<int, std::vector<int>, std::greater<int>>;

    std::uniform_int_distribution<int> weight_dist(1, 1'000'000);

    std::vector<MinPQ> heaps(cfg.components);
    std::vector<int> heap_sizes(cfg.components, 0);
    for (int c = 0; c < cfg.components; ++c) {
            for (int w : initial[c]) heaps[c].push(w);
            heap_sizes[c] = cfg.candidates_per_component;
    }

    std::mt19937 rng(seed);
    std::vector<int> active(cfg.components);
    for (int i = 0; i < cfg.components; ++i) active[i] = i;

    auto t0 = std::chrono::steady_clock::now();
    while (active.size() > 1) {
            std::shuffle(active.begin(), active.end(), rng);
            std::vector<int> next;
            next.reserve((active.size() + 1) / 2);

            for (size_t i = 0; i + 1 < active.size(); i += 2) {
                int a = active[i];
                int b = active[i + 1];

                if (heap_sizes[a] < heap_sizes[b]) std::swap(a, b);

                // Expensive in binary heap: element-by-element transfer.
                while (!heaps[b].empty()) {
                    heaps[a].push(heaps[b].top());
                    heaps[b].pop();
                }
                heap_sizes[a] += heap_sizes[b];
                heap_sizes[b] = 0;

                for (int k = 0; k < cfg.extracts_per_merge; ++k) {
                    if (!heaps[a].empty()) {
                        heaps[a].pop();
                        heap_sizes[a]--;
                    }
                }

                for (int k = 0; k < cfg.inserts_per_merge; ++k) {
                    heaps[a].push(weight_dist(rng));
                    heap_sizes[a]++;
                }

                next.push_back(a);
            }

            if (active.size() % 2 == 1) {
                next.push_back(active.back());
            }
            active.swap(next);
    }

    auto t1 = std::chrono::steady_clock::now();
    return time_ms(t0, t1);
}

long long run_soft_mst_like(const MstLikeBenchmarkConfig& cfg,
                            const std::vector<std::vector<int>>& initial,
                            float epsilon,
                            int seed) {
    set_R(epsilon);

    std::uniform_int_distribution<int> weight_dist(1, 1'000'000);
    std::vector<soft_heap> heaps(cfg.components);
    for (int c = 0; c < cfg.components; ++c) {
        for (int w : initial[c]) insert(heaps[c], w);
    }

    std::mt19937 rng(seed);
    std::vector<int> active(cfg.components);
    for (int i = 0; i < cfg.components; ++i) active[i] = i;

    auto t0 = std::chrono::steady_clock::now();
    while (active.size() > 1) {
            std::shuffle(active.begin(), active.end(), rng);
            std::vector<int> next;
            next.reserve((active.size() + 1) / 2);

            for (size_t i = 0; i + 1 < active.size(); i += 2) {
                int a = active[i];
                int b = active[i + 1];

                if (heaps[a].size < heaps[b].size) std::swap(a, b);

                heaps[a] = meld_heaps(heaps[a], heaps[b]);
                heaps[b] = soft_heap();

                int out = 0;
                for (int k = 0; k < cfg.extracts_per_merge; ++k) {
                    extract_min(heaps[a], out);
                }

                for (int k = 0; k < cfg.inserts_per_merge; ++k) {
                    insert(heaps[a], weight_dist(rng));
                }

                next.push_back(a);
            }

            if (active.size() % 2 == 1) {
                next.push_back(active.back());
            }
            active.swap(next);
    }

    auto t1 = std::chrono::steady_clock::now();
    return time_ms(t0, t1);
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

void run_demo_showcase() {
    std::cout << "Demo with small sequence:" << std::endl;
    std::vector<int> demo_values = generate_random_numbers(1024, -1024, 1024);
    soft_heap heap;
    std::priority_queue<int, std::vector<int>, std::greater<int>> pq;

    std::cout << "Demo insert sequence: ";
    for (int v : demo_values) {
        std::cout << v << " ";
        insert(heap, v);
        pq.push(v);
    }
    std::cout << std::endl;

    std::cout << "Soft heap after demo inserts:" << std::endl;
    print_heap(heap);
    std::cout << "Corrupted count: " << corrupted_count(heap) << std::endl;

    int heap_min = 0;
    if (find_min(heap, heap_min) == 0) {
        std::cout << "Find min: soft_heap=" << heap_min
                  << ", std::priority_queue=" << pq.top() << std::endl;
    }

    std::cout << "Extracting 5 elements (soft heap vs priority_queue):" << std::endl;
    for (int i = 0; i < 5; ++i) {
        int soft_val = 0;
        if (extract_min(heap, soft_val) == 0 && !pq.empty()) {
            int pq_val = pq.top();
            pq.pop();
            std::cout << "  soft_heap=" << soft_val << ", pq=" << pq_val << std::endl;
        }
    }
}

long long run_soft_heap_scaling_trial(const std::vector<int>& data, int n) {
    soft_heap heap;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) {
        insert(heap, data[i]);
    }
    int out = 0;
    while (heap.size > 0) {
        extract_min(heap, out);
    }
    auto t1 = std::chrono::steady_clock::now();
    return time_ms(t0, t1);
}

long long run_priority_queue_scaling_trial(const std::vector<int>& data, int n) {
    std::priority_queue<int, std::vector<int>, std::greater<int>> pq;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) {
        pq.push(data[i]);
    }
    auto t1 = std::chrono::steady_clock::now();
    return time_ms(t0, t1);
}

void benchmark_scaling() {
    std::cout << "-----------------" << std::endl;
    std::cout << "Benchmark (build only, same data prefixes)" << std::endl;

    const std::vector<int> sizes = {10000, 50000, 100000, 500000, 1000000};
    const int max_n = sizes.back();
    std::mt19937 rng(123456);
    std::uniform_int_distribution<int> dist(-2048 * 10, 2048 * 10);
    std::vector<int> data;
    data.reserve(max_n);
    for (int i = 0; i < max_n; ++i) {
        data.push_back(dist(rng));
    }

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
            for (int& num : data) {
                num = dist(rng);
            }

            soft_heap heap;
            for (int num : data) {
                insert(heap, num);
            }

            int corrupted = corrupted_count(heap);
            float corrupted_percentage = (corrupted / (float)size) * 100.0f;

            std::cout << "  Size: " << size
                      << " | Corrupted count: " << corrupted
                      << " | Corrupted %: " << corrupted_percentage << "%\n";
        }

        std::cout << "-----------------------------------\n";
    }
}



int main() {
    const float epsilon = 0.5f;
    set_R(epsilon);
    std::cout << "PARAM R: " << R << " (epsilon=" << epsilon << ")" << std::endl;
    std::cout << "Testing Soft Heap Implementation" << std::endl;
    std::cout << "-----------------" << std::endl;
    run_demo_showcase();
    benchmark_scaling();

    test_epsilon_vs_error_count();
    benchmark_mst();
}