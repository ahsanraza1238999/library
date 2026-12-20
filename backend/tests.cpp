// Tests for the trees and the Library. Build: g++ -std=c++17 tests.cpp -o tests -pthread
#include <cassert>
#include <iostream>
#define NO_MAIN
#include "main.cpp"

static int passed = 0;
#define CHECK(cond)   \
    do                \
    {                 \
        assert(cond); \
    } while (0)
#define PASS(name)                             \
    do                                         \
    {                                          \
        passed++;                              \
        std::cout << "  ok  " << name << "\n"; \
    } while (0)

static Book make(long long isbn) { return Book{isbn, "Title " + std::to_string(isbn), "Author"}; }

static bool contains(const std::string &text, const std::string &part)
{
    return text.find(part) != std::string::npos;
}

template <class Tree>
static bool inorderIsSorted(const Tree &tree, int expectedCount)
{
    Book *books = new Book[expectedCount + 1];
    int n = tree.toArray(books);
    bool sorted = (n == expectedCount);
    for (int i = 1; i < n; i++)
        if (books[i - 1].isbn >= books[i].isbn)
            sorted = false;
    delete[] books;
    return sorted;
}

static void testBstBasics()
{
    BST t;
    int steps = 0;
    CHECK(t.getHeight() == 0 && t.countNodes() == 0 && t.rootIsbn() == -1);
    CHECK(t.search(5, steps) == nullptr && steps == 0);
    CHECK(!t.remove(5));
    CHECK(t.toJson() == "null");

    long long keys[] = {50, 30, 70, 20, 40};
    for (long long k : keys)
        CHECK(t.insert(make(k)));
    CHECK(!t.insert(make(40))); // duplicate
    CHECK(t.countNodes() == 5 && t.getHeight() == 3);
    CHECK(t.search(40, steps) != nullptr && steps == 3);
    CHECK(t.search(45, steps) == nullptr);
    CHECK(inorderIsSorted(t, 5));
    PASS("BST insert, search, duplicates, empty tree");
}

static void testBstDeletion()
{
    BST t;
    long long keys[] = {50, 30, 70, 20, 40, 60, 80, 35};
    for (long long k : keys)
        t.insert(make(k));

    CHECK(t.remove(20) && t.lastDeleteCase == "leaf");      // leaf
    CHECK(t.remove(40) && t.lastDeleteCase == "one child"); // 40 has only child 35
    int steps = 0;
    CHECK(t.search(35, steps) != nullptr && t.search(40, steps) == nullptr);
    CHECK(t.remove(50) && t.lastDeleteCase == "two children"); // root, successor is 60
    CHECK(t.rootIsbn() == 60);
    CHECK(t.countNodes() == 5 && inorderIsSorted(t, 5));
    CHECK(!t.remove(999));
    PASS("BST deletion: leaf, one child, two children");
}

static void testBstChain()
{
    BST t;
    for (int i = 1; i <= 7; i++)
        t.insert(make(i));
    CHECK(t.getHeight() == 7 && t.worstBalance() == 6);
    PASS("BST sorted input becomes a chain (height 7)");
}

static void testAvlRotations()
{
    struct Case
    {
        const char *name;
        long long keys[3];
    };
    Case cases[] = {{"LL", {30, 20, 10}}, {"RR", {10, 20, 30}}, {"LR", {30, 10, 20}}, {"RL", {10, 30, 20}}};
    for (const Case &c : cases)
    {
        AVL t;
        for (long long k : c.keys)
            t.insert(make(k));
        CHECK(contains(t.lastRotations, c.name));
        CHECK(t.rootIsbn() == 20 && t.getHeight() == 2 && t.worstBalance() == 0);
        CHECK(inorderIsSorted(t, 3));
        PASS((std::string("AVL rotation ") + c.name).c_str());
    }
}

static void testAvlSortedInsert()
{
    AVL t;
    for (int i = 1001; i <= 1007; i++)
        t.insert(make(i));
    CHECK(t.getHeight() == 3 && t.rootIsbn() == 1004 && t.worstBalance() == 0);

    AVL big;
    for (int i = 1; i <= 1023; i++)
        big.insert(make(i));
    CHECK(big.getHeight() == 10 && big.worstBalance() <= 1);
    CHECK(!big.insert(make(500)));
    PASS("AVL sorted input stays balanced (7 -> 3, 1023 -> 10)");
}

static void testAvlDeletion()
{
    AVL ll; // delete causes an LL rotation
    long long a[] = {20, 10, 30, 5};
    for (long long k : a)
        ll.insert(make(k));
    CHECK(ll.remove(30));
    CHECK(contains(ll.lastRotations, "LL") && ll.rootIsbn() == 10 && ll.worstBalance() <= 1);

    AVL lr; // delete causes an LR rotation
    long long b[] = {20, 10, 30, 15};
    for (long long k : b)
        lr.insert(make(k));
    CHECK(lr.remove(30));
    CHECK(contains(lr.lastRotations, "LR") && lr.rootIsbn() == 15 && lr.worstBalance() <= 1);

    AVL e;
    CHECK(!e.remove(1) && e.getHeight() == 0 && e.toJson() == "null");
    PASS("AVL deletion rebalances (LL and LR cases), empty tree");
}

static void testStress()
{
    BST bst;
    AVL avl;
    unsigned long long seed = 12345;
    int inserted = 0;
    for (int i = 0; i < 600; i++)
    {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        long long key = (long long)((seed >> 33) % 2000) + 1;
        bool a = bst.insert(make(key));
        bool b = avl.insert(make(key));
        CHECK(a == b);
        if (a)
            inserted++;
        CHECK(avl.worstBalance() <= 1);
    }
    int removed = 0;
    for (long long key = 1; key <= 2000; key += 2)
    {
        bool a = bst.remove(key);
        bool b = avl.remove(key);
        CHECK(a == b);
        if (a)
            removed++;
        CHECK(avl.worstBalance() <= 1);
    }
    int left = inserted - removed;
    CHECK(bst.countNodes() == left && avl.countNodes() == left);
    CHECK(inorderIsSorted(bst, left) && inorderIsSorted(avl, left));
    CHECK(avl.getHeight() <= bst.getHeight());
    PASS("Stress: 600 random inserts and many deletes keep both trees valid and in sync");
}

static void testLibrary()
{
    Library lib;
    int status = 0;
    CHECK(contains(lib.getBooks(), "\"count\":0"));
    CHECK(contains(lib.compare(0), "\"total\":0"));
    lib.deleteBook(1, status);
    CHECK(status == 404);

    lib.addBook(make(1001), status);
    CHECK(status == 201);
    lib.addBook(make(1002), status);
    CHECK(status == 201);
    std::string third = lib.addBook(make(1003), status);
    CHECK(status == 201 && contains(third, "RR at 1001"));
    CHECK(contains(third, "\"bstHeight\":3") && contains(third, "\"avlHeight\":2"));

    std::string dup = lib.addBook(make(1002), status);
    CHECK(status == 409 && contains(dup, "already exists"));
    Book bad = {0, "x", "y"};
    lib.addBook(bad, status);
    CHECK(status == 400);
    Book blank = {5, "", "y"};
    lib.addBook(blank, status);
    CHECK(status == 400);

    std::string found = lib.findBook(1003, status);
    CHECK(status == 200 && contains(found, "\"bst\":{\"steps\":3}") && contains(found, "\"avl\":{\"steps\":2}"));
    lib.findBook(9999, status);
    CHECK(status == 404);

    CHECK(contains(lib.getStats(), "\"total\":3") && contains(lib.getStats(), "\"inSync\":true"));
    std::string cmp = lib.compare(1003);
    CHECK(contains(cmp, "shorter by 1 levels") && contains(cmp, "\"probe\""));

    lib.deleteBook(1002, status);
    CHECK(status == 200);
    CHECK(contains(lib.getStats(), "\"total\":2") && contains(lib.getStats(), "\"inSync\":true"));
    CHECK(contains(lib.recentLog(), "Deleted 1002"));

    lib.clearAll();
    CHECK(contains(lib.getStats(), "\"total\":0"));
    lib.loadSample();
    CHECK(contains(lib.compare(0), "\"height\":7") && contains(lib.compare(0), "The AVL tree is shorter by 4 levels."));
    PASS("Library: sync, duplicates, validation, search counts, compare, log, sample data");
}

int main()
{
    testBstBasics();
    testBstDeletion();
    testBstChain();
    testAvlRotations();
    testAvlSortedInsert();
    testAvlDeletion();
    testStress();
    testLibrary();
    std::cout << passed << " test groups passed\n";
    return 0;
}