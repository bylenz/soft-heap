#include <list>

const int MAX_R = 64;
const int key_inf = 1e9;

struct Node {
    int ckey;
    std::list<int> clist;
    int rank;
    Node* left;
    Node* right;
    Node* suffix_min;
};

class SoftHeap {
   private:
    int r;  // minimun of elements in clist
    std::array<Node*, MAX_R> roots;
    int max_rank;

   public:
    SoftHeap(int r);
    void deleteTree(Node* node);
    ~SoftHeap();
    void insert(int key);
    int extract_min();
    void sift(Node* node);
    Node* combine(Node* node1, Node* node2);
    void meld(SoftHeap* other);
    void update_suffix_min();
};
