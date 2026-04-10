#include "soft_heap.hpp"

SoftHeap::SoftHeap(int r) : r(r), max_rank(0) {
    for (int i = 0; i < MAX_R; ++i) {
        roots[i] = nullptr;
    }
}

void SoftHeap::deleteTree(Node* node) {
    if (node != nullptr) {
        deleteTree(node->left);
        deleteTree(node->right);
        delete node;
    }
}

SoftHeap::~SoftHeap() {
    for (int i = 0; i < MAX_R; ++i) {
        deleteTree(roots[i]);
    }
}

void SoftHeap::sift(Node* x) {
    while (x->clist.size() < r and (x->left != nullptr or x->right != nullptr)) {
        int ckey_left = x->left ? x->left->ckey : key_inf;
        int ckey_right = x->right ? x->right->ckey : key_inf;

        if (ckey_right < ckey_left) {
            std::swap(x->left, x->right);
        }
        x->clist.splice(x->clist.end(), x->left->clist);

        x->ckey = x->left->ckey;

        if (x->left->left == nullptr and x->left->right == nullptr) {
            delete x->left;
            x->left = x->right;
            x->right = nullptr;
        } else {
            sift(x->left);
        }
    }
}

Node* SoftHeap::combine(Node* node1, Node* node2) {
    if (node1->ckey > node2->ckey) {
        std::swap(node1, node2);
    }

    node2->right = node1->left;
    node1->left = node2;
    node1->right = nullptr;
    node1->rank++;

    sift(node1);

    return node1;
}

void SoftHeap::update_suffix_min() {
    Node* min_now = nullptr;

    for (int i = max_rank; i >= 0; --i) {
        if (roots[i] != nullptr) {
            if (min_now == nullptr || roots[i]->ckey <= min_now->ckey) {
                min_now = roots[i];
            }
            roots[i]->suffix_min = min_now;
        }
    }
}

void SoftHeap::meld(SoftHeap* other) {
    Node* carry = nullptr;

    for (int i = 0; i < MAX_R; i++) {
        Node* a = this->roots[i];
        Node* b = other->roots[i];
        other->roots[i] = nullptr;

        int cantidad = (a != nullptr) + (b != nullptr) + (carry != nullptr);

        if (cantidad == 0) {
            this->roots[i] = nullptr;
            carry = nullptr;
        } else if (cantidad == 1) {
            this->roots[i] = (a != nullptr) ? a : (b != nullptr) ? b : carry;
            carry = nullptr;
        } else if (cantidad == 2) {
            this->roots[i] = nullptr;
            if (a == nullptr)
                carry = combine(b, carry);
            else if (b == nullptr)
                carry = combine(a, carry);
            else
                carry = combine(a, b);
        } else {
            this->roots[i] = carry;
            carry = combine(a, b);
        }

        if (this->roots[i] != nullptr) this->max_rank = i;
    }

    update_suffix_min();
}

void SoftHeap::insert(int key) {
    Node* nuevo = new Node();
    nuevo->ckey = key;
    nuevo->rank = 0;
    nuevo->left = nullptr;
    nuevo->right = nullptr;
    nuevo->suffix_min = nullptr;
    nuevo->clist.push_back(key);

    SoftHeap* temporal = new SoftHeap(this->r);
    temporal->roots[0] = nuevo;
    temporal->max_rank = 0;

    this->meld(temporal);
    delete temporal;
}

int SoftHeap::extract_min() {
    Node* nodo_min = nullptr;
    for (int i = 0; i <= max_rank; i++) {
        if (roots[i] != nullptr) {
            nodo_min = roots[i]->suffix_min;
            break;
        }
    }

    int elem = nodo_min->clist.front();
    nodo_min->clist.pop_front();

    if (nodo_min->clist.empty()) {
        roots[nodo_min->rank] = nullptr;

        if (nodo_min->left != nullptr || nodo_min->right != nullptr) {
            SoftHeap* temporal = new SoftHeap(this->r);

            if (nodo_min->left != nullptr) {
                temporal->roots[nodo_min->left->rank] = nodo_min->left;
                temporal->max_rank = nodo_min->left->rank;
            }
            if (nodo_min->right != nullptr) {
                temporal->roots[nodo_min->right->rank] = nodo_min->right;
                temporal->max_rank = std::max(temporal->max_rank, nodo_min->right->rank);
            }

            nodo_min->left = nullptr;
            nodo_min->right = nullptr;
            delete nodo_min;

            this->meld(temporal);
            delete temporal;
        } else {
            delete nodo_min;
        }
    }

    update_suffix_min();
    return elem;
}
