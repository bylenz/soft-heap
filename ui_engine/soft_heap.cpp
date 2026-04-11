#include <engine/soft_heap.hpp>

#include <algorithm>
#include <climits>
#include <cmath>
#include <iostream>
// Soft heap implementation based on Kaplan - Zwick 2009
static int R = 1;

soft_node::soft_node(int key)
{
    ckey = key;
    rank = 0;
    elements.push_back(key);
}

void sift(soft_node *node)
{
    if (!node)
        return;

    node->elements.clear();
    node->ckey = INT_MAX;

    if (!node->left && !node->right)
        return;

    // R=1 should start expanding capacity from rank 1.
    const unsigned int max_capacity = (node->rank < R) ? 1u : (1u << (node->rank - R + 1));

    while (node->elements.size() < max_capacity && (node->left || node->right))
    {
        // Always steal from the child with the lower ckey.
        if (!node->left || (node->right && node->right->ckey < node->left->ckey))
            std::swap(node->left, node->right);

        node->elements.splice(node->elements.end(), node->left->elements);
        node->ckey = node->left->ckey;

        if (!node->left->left && !node->left->right)
        {
            soft_node *old_left = node->left;
            node->left = node->right;
            node->right = nullptr;
            delete old_left;
        }
        else
        {
            sift(node->left);
        }
    }
}

soft_node *meld_trees(soft_node *t1, soft_node *t2)
{
    if (!t2)
        return t1;
    if (!t1)
        return t2;
    if (t1->rank != t2->rank)
        return nullptr;

    soft_node *new_tree = new soft_node();
    new_tree->rank = t1->rank + 1;
    new_tree->left = t1;
    new_tree->right = t2;
    sift(new_tree);
    return new_tree;
}

soft_node *find_min_root(const soft_heap &heap)
{
    soft_node *min_node = nullptr;
    soft_node *current = heap.first;
    while (current)
    {
        if (!min_node || current->ckey < min_node->ckey)
            min_node = current;
        current = current->next;
    }
    return min_node;
}

soft_heap meld_heaps(soft_heap &h1, soft_heap &h2)
{
    if (h1.first == nullptr)
        return h2;
    if (h2.first == nullptr)
        return h1;

    soft_heap merged;
    merged.size = h1.size + h2.size;

    soft_node *it1 = h1.first;
    soft_node *it2 = h2.first;
    soft_node *carry = nullptr;
    soft_node *tail = nullptr;

    auto append_to_result = [&](soft_node *node)
    {
        node->prev = nullptr;
        node->next = nullptr;
        if (!merged.first)
        {
            merged.first = node;
            tail = node;
        }
        else
        {
            node->prev = tail;
            tail->next = node;
            tail = node;
        }
    };

    while (it1 || it2 || carry)
    {
        soft_node *t1 = it1;
        soft_node *t2 = it2;
        soft_node *next1 = it1 ? it1->next : nullptr;
        soft_node *next2 = it2 ? it2->next : nullptr;

        const int d1 = t1 ? t1->rank : INT_MAX;
        const int d2 = t2 ? t2->rank : INT_MAX;
        const int dc = carry ? carry->rank : INT_MAX;
        const int min_degree = std::min({d1, d2, dc});

        soft_node *a = (d1 == min_degree) ? t1 : nullptr;
        soft_node *b = (d2 == min_degree) ? t2 : nullptr;
        soft_node *c = (dc == min_degree) ? carry : nullptr;
        const int count = (a != nullptr) + (b != nullptr) + (c != nullptr);

        if (count == 1)
        {
            soft_node *tree_to_add = a ? a : (b ? b : c);
            append_to_result(tree_to_add);
            carry = nullptr;
        }
        else if (count == 2)
        {
            if (!a)
                carry = meld_trees(b, c);
            else if (!b)
                carry = meld_trees(a, c);
            else
                carry = meld_trees(a, b);
        }
        else
        {
            append_to_result(carry);
            carry = meld_trees(a, b);
        }

        it1 = (d1 == min_degree) ? next1 : it1;
        it2 = (d2 == min_degree) ? next2 : it2;
    }

    merged.min_root = find_min_root(merged);
    return merged;
}

void insert(soft_heap &heap, int key)
{
    soft_node *new_node = new soft_node(key);
    soft_heap tmp;
    tmp.first = new_node;
    tmp.min_root = new_node;
    tmp.size = 1;
    heap = meld_heaps(heap, tmp);
}

int extract_min(soft_heap &heap, int &min_key)
{
    if (!heap.first || heap.size == 0)
        return -1;

    soft_node *min_tree = heap.min_root;
    if (!min_tree)
        return -1;

    min_key = min_tree->elements.front();
    min_tree->elements.pop_front();
    heap.size--;

    if (min_tree->elements.empty())
    {
        sift(min_tree);
        if (min_tree->elements.empty())
        {
            if (min_tree->prev)
                min_tree->prev->next = min_tree->next;
            if (min_tree->next)
                min_tree->next->prev = min_tree->prev;
            if (heap.first == min_tree)
                heap.first = min_tree->next;

            soft_node *left_child = min_tree->left;
            soft_node *right_child = min_tree->right;
            delete min_tree;

            auto reinsert_orphan = [&](soft_node *child)
            {
                if (!child)
                    return;
                soft_heap tmp;
                tmp.first = child;
                tmp.min_root = find_min_root(tmp);
                heap = meld_heaps(heap, tmp);
            };

            reinsert_orphan(left_child);
            reinsert_orphan(right_child);
        }
    }

    heap.min_root = find_min_root(heap);
    return 0;
}

int find_min(soft_heap &heap, int &min_key)
{
    if (!heap.first || heap.size <= 0)
        return -1;
    heap.min_root = heap.min_root ? heap.min_root : find_min_root(heap);
    if (!heap.min_root)
        return -1;
    if (heap.min_root->elements.empty())
        return -1;
    min_key = heap.min_root->elements.front();
    return 0;
}

static int find_total_corrupted(soft_node *node)
{
    if (!node)
        return 0;
    int count = static_cast<int>(node->elements.size()) - 1;
    count += find_total_corrupted(node->left);
    count += find_total_corrupted(node->right);
    return count;
}

int corrupted_count(const soft_heap &heap)
{
    int total = 0;
    soft_node *current = heap.first;
    while (current)
    {
        total += find_total_corrupted(current);
        current = current->next;
    }
    return total;
}

void clear_tree(soft_node *node)
{
    if (!node)
        return;
    clear_tree(node->left);
    clear_tree(node->right);
    delete node;
}

void clear_heap(soft_heap &heap)
{
    soft_node *current = heap.first;
    while (current)
    {
        soft_node *next = current->next;
        current->prev = nullptr;
        current->next = nullptr;
        clear_tree(current);
        current = next;
    }
    heap.first = nullptr;
    heap.min_root = nullptr;
    heap.size = 0;
}

int set_R(float eps, int m)
{
    R = m + static_cast<int>(std::ceil(std::log2(1.0f / eps)));
    std::cout << "Set R to " << R << " for epsilon=" << eps << " and m=" << m << std::endl;
    return R;
}

int get_R()
{
    return R;
}

