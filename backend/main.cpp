// Library Catalogue backend: manual BST + AVL tree behind a small HTTP/JSON API.
// Sections: Book, BST, AVL, Library, HTTP server. httplib.h is used for networking only.
// Build: g++ -std=c++17 -O2 main.cpp -o library_server -pthread
#include <httplib.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>

// ======================================================================
// BOOK
// ======================================================================
struct Book
{
    long long isbn; // key used by both trees
    std::string title;
    std::string author;
};

// Helpers used when the trees and the library build JSON text for the frontend.
inline std::string jsonEscape(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); i++)
    {
        char c = s[i];
        if (c == '"')
            out += "\\\"";
        else if (c == '\\')
            out += "\\\\";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else if ((unsigned char)c < 0x20)
            out += ' ';
        else
            out += c;
    }
    return out;
}

inline std::string bookJson(const Book &b)
{
    return "{\"isbn\":\"" + std::to_string(b.isbn) + "\",\"title\":\"" + jsonEscape(b.title) +
           "\",\"author\":\"" + jsonEscape(b.author) + "\"}";
}

// ======================================================================
// BINARY SEARCH TREE
// ======================================================================
struct BSTNode
{
    Book data;
    BSTNode *left;
    BSTNode *right;
    BSTNode(const Book &b) : data(b), left(nullptr), right(nullptr) {}
};

class BST
{
public:
    BST();
    ~BST();
    BST(const BST &) = delete;
    BST &operator=(const BST &) = delete;

    bool insert(const Book &book);                        // false if the ISBN already exists
    const Book *search(long long isbn, int &steps) const; // steps = nodes compared
    bool remove(long long isbn);
    int toArray(Book *out) const; // inorder, returns how many were written
    int getHeight() const;        // empty = 0, leaf = 1
    int countNodes() const;
    int worstBalance() const;   // largest |left height - right height|
    long long rootIsbn() const; // -1 when the tree is empty
    std::string toJson() const;
    void clear();

    std::string lastDeleteCase; // "leaf", "one child" or "two children"

private:
    BSTNode *root;

    static void destroy(BSTNode *node);
    static BSTNode *insertNode(BSTNode *node, const Book &book, bool &added);
    BSTNode *removeNode(BSTNode *node, long long isbn, bool &removed);
    static void fillArray(BSTNode *node, Book *out, int &index);
    static int height(BSTNode *node);
    static int count(BSTNode *node);
    static int checkBalance(BSTNode *node, int &worst);
    static std::string nodeJson(BSTNode *node);
};

BST::BST() : root(nullptr) {}

BST::~BST() { destroy(root); }

void BST::destroy(BSTNode *node)
{
    if (node == nullptr)
        return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}

void BST::clear()
{
    destroy(root);
    root = nullptr;
}

bool BST::insert(const Book &book)
{
    bool added = false;
    root = insertNode(root, book, added);
    return added;
}

BSTNode *BST::insertNode(BSTNode *node, const Book &book, bool &added)
{
    if (node == nullptr)
    {
        added = true;
        return new BSTNode(book);
    }
    if (book.isbn < node->data.isbn)
        node->left = insertNode(node->left, book, added);
    else if (book.isbn > node->data.isbn)
        node->right = insertNode(node->right, book, added);
    return node; // equal ISBN: nothing is added
}

const Book *BST::search(long long isbn, int &steps) const
{
    steps = 0;
    BSTNode *current = root;
    while (current != nullptr)
    {
        steps++;
        if (isbn == current->data.isbn)
            return &current->data;
        current = (isbn < current->data.isbn) ? current->left : current->right;
    }
    return nullptr;
}

bool BST::remove(long long isbn)
{
    bool removed = false;
    root = removeNode(root, isbn, removed);
    return removed;
}

BSTNode *BST::removeNode(BSTNode *node, long long isbn, bool &removed)
{
    if (node == nullptr)
        return nullptr;

    if (isbn < node->data.isbn)
    {
        node->left = removeNode(node->left, isbn, removed);
    }
    else if (isbn > node->data.isbn)
    {
        node->right = removeNode(node->right, isbn, removed);
    }
    else
    {
        removed = true;
        if (node->left == nullptr && node->right == nullptr)
        {
            lastDeleteCase = "leaf";
            delete node;
            return nullptr;
        }
        if (node->left == nullptr || node->right == nullptr)
        {
            lastDeleteCase = "one child";
            BSTNode *child = (node->left != nullptr) ? node->left : node->right;
            delete node;
            return child;
        }
        // Two children: copy the inorder successor, then delete it from the right subtree.
        BSTNode *successor = node->right;
        while (successor->left != nullptr)
            successor = successor->left;
        node->data = successor->data;
        bool ignored = false;
        node->right = removeNode(node->right, successor->data.isbn, ignored);
        lastDeleteCase = "two children"; // set last, the inner call overwrote it
    }
    return node;
}

int BST::toArray(Book *out) const
{
    int index = 0;
    fillArray(root, out, index);
    return index;
}

void BST::fillArray(BSTNode *node, Book *out, int &index)
{
    if (node == nullptr)
        return;
    fillArray(node->left, out, index);
    out[index++] = node->data;
    fillArray(node->right, out, index);
}

int BST::height(BSTNode *node)
{
    if (node == nullptr)
        return 0;
    int l = height(node->left);
    int r = height(node->right);
    return 1 + (l > r ? l : r);
}

int BST::getHeight() const { return height(root); }

int BST::count(BSTNode *node)
{
    if (node == nullptr)
        return 0;
    return 1 + count(node->left) + count(node->right);
}

int BST::countNodes() const { return count(root); }

int BST::checkBalance(BSTNode *node, int &worst)
{
    if (node == nullptr)
        return 0;
    int l = checkBalance(node->left, worst);
    int r = checkBalance(node->right, worst);
    int diff = (l > r) ? l - r : r - l;
    if (diff > worst)
        worst = diff;
    return 1 + (l > r ? l : r);
}

int BST::worstBalance() const
{
    int worst = 0;
    checkBalance(root, worst);
    return worst;
}

long long BST::rootIsbn() const { return root == nullptr ? -1 : root->data.isbn; }

std::string BST::nodeJson(BSTNode *node)
{
    if (node == nullptr)
        return "null";
    return "{\"isbn\":\"" + std::to_string(node->data.isbn) + "\",\"title\":\"" +
           jsonEscape(node->data.title) + "\",\"left\":" + nodeJson(node->left) +
           ",\"right\":" + nodeJson(node->right) + "}";
}

std::string BST::toJson() const { return nodeJson(root); }

// ======================================================================
// AVL TREE
// ======================================================================
struct AVLNode
{
    Book data;
    AVLNode *left;
    AVLNode *right;
    int height;
    AVLNode(const Book &b) : data(b), left(nullptr), right(nullptr), height(1) {}
};

class AVL
{
public:
    AVL();
    ~AVL();
    AVL(const AVL &) = delete;
    AVL &operator=(const AVL &) = delete;

    bool insert(const Book &book);                        // false if the ISBN already exists
    const Book *search(long long isbn, int &steps) const; // steps = nodes compared
    bool remove(long long isbn);
    int toArray(Book *out) const; // inorder
    int getHeight() const;        // empty = 0, leaf = 1
    int countNodes() const;
    int getRootBalance() const;
    int worstBalance() const;   // largest |balance factor| in the tree
    long long rootIsbn() const; // -1 when the tree is empty
    std::string toJson() const;
    void clear();

    // Filled by the last insert/remove, e.g. "RR at 1001, LL at 1004"
    std::string lastRotations;
    int lastRotationCount;

private:
    AVLNode *root;

    static void destroy(AVLNode *node);
    static int height(AVLNode *node);
    static void updateHeight(AVLNode *node);
    static int getBalance(AVLNode *node);
    static AVLNode *rotateLeft(AVLNode *x);
    static AVLNode *rotateRight(AVLNode *y);
    AVLNode *rebalance(AVLNode *node);
    void noteRotation(const char *kind, AVLNode *node);
    AVLNode *insertNode(AVLNode *node, const Book &book, bool &added);
    AVLNode *removeNode(AVLNode *node, long long isbn, bool &removed);
    static void fillArray(AVLNode *node, Book *out, int &index);
    static int count(AVLNode *node);
    static void checkBalance(AVLNode *node, int &worst);
    static std::string nodeJson(AVLNode *node);
};

AVL::AVL() : lastRotationCount(0), root(nullptr) {}

AVL::~AVL() { destroy(root); }

void AVL::destroy(AVLNode *node)
{
    if (node == nullptr)
        return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}

void AVL::clear()
{
    destroy(root);
    root = nullptr;
    lastRotations = "";
    lastRotationCount = 0;
}

int AVL::height(AVLNode *node) { return (node == nullptr) ? 0 : node->height; }

void AVL::updateHeight(AVLNode *node)
{
    int l = height(node->left);
    int r = height(node->right);
    node->height = 1 + (l > r ? l : r);
}

int AVL::getBalance(AVLNode *node)
{
    return (node == nullptr) ? 0 : height(node->left) - height(node->right);
}

AVLNode *AVL::rotateRight(AVLNode *y)
{
    AVLNode *x = y->left;
    AVLNode *T2 = x->right;
    x->right = y;
    y->left = T2;
    updateHeight(y); // y is lower now, so it goes first
    updateHeight(x);
    return x;
}

AVLNode *AVL::rotateLeft(AVLNode *x)
{
    AVLNode *y = x->right;
    AVLNode *T2 = y->left;
    y->left = x;
    x->right = T2;
    updateHeight(x);
    updateHeight(y);
    return y;
}

void AVL::noteRotation(const char *kind, AVLNode *node)
{
    if (!lastRotations.empty())
        lastRotations += ", ";
    lastRotations += std::string(kind) + " at " + std::to_string(node->data.isbn);
    lastRotationCount++;
}

// Shared by insert and remove: refresh the height, then fix a +2 / -2 balance factor.
AVLNode *AVL::rebalance(AVLNode *node)
{
    updateHeight(node);
    int balance = getBalance(node);

    if (balance > 1)
    { // left side too heavy
        if (getBalance(node->left) < 0)
        { // Left-Right case
            noteRotation("LR", node);
            node->left = rotateLeft(node->left);
        }
        else
        {
            noteRotation("LL", node);
        }
        return rotateRight(node);
    }
    if (balance < -1)
    { // right side too heavy
        if (getBalance(node->right) > 0)
        { // Right-Left case
            noteRotation("RL", node);
            node->right = rotateRight(node->right);
        }
        else
        {
            noteRotation("RR", node);
        }
        return rotateLeft(node);
    }
    return node;
}

bool AVL::insert(const Book &book)
{
    lastRotations = "";
    lastRotationCount = 0;
    bool added = false;
    root = insertNode(root, book, added);
    return added;
}

AVLNode *AVL::insertNode(AVLNode *node, const Book &book, bool &added)
{
    if (node == nullptr)
    {
        added = true;
        return new AVLNode(book);
    }
    if (book.isbn < node->data.isbn)
        node->left = insertNode(node->left, book, added);
    else if (book.isbn > node->data.isbn)
        node->right = insertNode(node->right, book, added);
    else
        return node;
    return rebalance(node);
}

const Book *AVL::search(long long isbn, int &steps) const
{
    steps = 0;
    AVLNode *current = root;
    while (current != nullptr)
    {
        steps++;
        if (isbn == current->data.isbn)
            return &current->data;
        current = (isbn < current->data.isbn) ? current->left : current->right;
    }
    return nullptr;
}

bool AVL::remove(long long isbn)
{
    lastRotations = "";
    lastRotationCount = 0;
    bool removed = false;
    root = removeNode(root, isbn, removed);
    return removed;
}

AVLNode *AVL::removeNode(AVLNode *node, long long isbn, bool &removed)
{
    if (node == nullptr)
        return nullptr;

    if (isbn < node->data.isbn)
    {
        node->left = removeNode(node->left, isbn, removed);
    }
    else if (isbn > node->data.isbn)
    {
        node->right = removeNode(node->right, isbn, removed);
    }
    else
    {
        removed = true;
        if (node->left == nullptr || node->right == nullptr)
        { // leaf or one child
            AVLNode *child = (node->left != nullptr) ? node->left : node->right;
            delete node;
            return child;
        }
        AVLNode *successor = node->right; // two children
        while (successor->left != nullptr)
            successor = successor->left;
        node->data = successor->data;
        bool ignored = false;
        node->right = removeNode(node->right, successor->data.isbn, ignored);
    }
    return rebalance(node);
}

int AVL::toArray(Book *out) const
{
    int index = 0;
    fillArray(root, out, index);
    return index;
}

void AVL::fillArray(AVLNode *node, Book *out, int &index)
{
    if (node == nullptr)
        return;
    fillArray(node->left, out, index);
    out[index++] = node->data;
    fillArray(node->right, out, index);
}

int AVL::getHeight() const { return height(root); }

int AVL::count(AVLNode *node)
{
    if (node == nullptr)
        return 0;
    return 1 + count(node->left) + count(node->right);
}

int AVL::countNodes() const { return count(root); }

int AVL::getRootBalance() const { return getBalance(root); }

void AVL::checkBalance(AVLNode *node, int &worst)
{
    if (node == nullptr)
        return;
    int b = getBalance(node);
    if (b < 0)
        b = -b;
    if (b > worst)
        worst = b;
    checkBalance(node->left, worst);
    checkBalance(node->right, worst);
}

int AVL::worstBalance() const
{
    int worst = 0;
    checkBalance(root, worst);
    return worst;
}

long long AVL::rootIsbn() const { return root == nullptr ? -1 : root->data.isbn; }

std::string AVL::nodeJson(AVLNode *node)
{
    if (node == nullptr)
        return "null";
    return "{\"isbn\":\"" + std::to_string(node->data.isbn) + "\",\"title\":\"" +
           jsonEscape(node->data.title) + "\",\"height\":" + std::to_string(node->height) +
           ",\"balance\":" + std::to_string(getBalance(node)) +
           ",\"left\":" + nodeJson(node->left) + ",\"right\":" + nodeJson(node->right) + "}";
}

std::string AVL::toJson() const { return nodeJson(root); }

// ======================================================================
// LIBRARY (keeps both trees in sync)
// ======================================================================
// Keeps the BST and the AVL tree holding exactly the same books.
// Every public function returns the JSON text that the API sends back.
class Library
{
public:
    Library();

    std::string addBook(const Book &book, int &status);
    std::string deleteBook(long long isbn, int &status);
    std::string findBook(long long isbn, int &status);
    std::string getBooks();
    std::string getStats();
    std::string getTree(bool avl);
    std::string compare(long long probeIsbn); // probeIsbn <= 0 means "no probe"
    std::string recentLog();
    std::string loadSample();
    std::string clearAll();

private:
    static const int LOG_SIZE = 20;

    BST bst;
    AVL avl;
    std::string logEntries[LOG_SIZE];
    int logCount;

    void record(const std::string &text);
    static std::string error(const std::string &message);
    static int idealHeight(int n);
};

Library::Library() : logCount(0) {}

std::string Library::error(const std::string &message)
{
    return "{\"ok\":false,\"error\":\"" + jsonEscape(message) + "\"}";
}

void Library::record(const std::string &text)
{
    logEntries[logCount % LOG_SIZE] = text;
    logCount++;
}

// Smallest height any binary tree with n nodes could have.
int Library::idealHeight(int n)
{
    int h = 0;
    while (((1LL << h) - 1) < n)
        h++;
    return h;
}

std::string Library::addBook(const Book &book, int &status)
{
    if (book.isbn <= 0)
    {
        status = 400;
        return error("ISBN must be a positive number.");
    }
    if (book.title.empty() || book.author.empty())
    {
        status = 400;
        return error("Title and author are required.");
    }
    int steps = 0;
    if (bst.search(book.isbn, steps) != nullptr)
    {
        status = 409;
        return error("A book with ISBN " + std::to_string(book.isbn) + " already exists.");
    }

    bst.insert(book);
    avl.insert(book);

    std::string rotations = avl.lastRotations.empty() ? "none" : avl.lastRotations;
    record("Added " + std::to_string(book.isbn) + " (AVL rotations: " + rotations + ")");
    status = 201;
    return "{\"ok\":true,\"book\":" + bookJson(book) + ",\"avlRotations\":\"" + jsonEscape(avl.lastRotations) +
           "\",\"rotationCount\":" + std::to_string(avl.lastRotationCount) +
           ",\"bstHeight\":" + std::to_string(bst.getHeight()) +
           ",\"avlHeight\":" + std::to_string(avl.getHeight()) + "}";
}

std::string Library::deleteBook(long long isbn, int &status)
{
    int steps = 0;
    const Book *found = bst.search(isbn, steps);
    if (found == nullptr)
    {
        status = 404;
        return error("No book with ISBN " + std::to_string(isbn) + " in the catalogue.");
    }
    Book removed = *found; // copy, the node is about to be freed

    bst.remove(isbn);
    avl.remove(isbn);

    std::string rotations = avl.lastRotations.empty() ? "none" : avl.lastRotations;
    record("Deleted " + std::to_string(isbn) + " (BST case: " + bst.lastDeleteCase + ", AVL rotations: " + rotations + ")");
    status = 200;
    return "{\"ok\":true,\"book\":" + bookJson(removed) + ",\"bstCase\":\"" + bst.lastDeleteCase +
           "\",\"avlRotations\":\"" + jsonEscape(avl.lastRotations) +
           "\",\"rotationCount\":" + std::to_string(avl.lastRotationCount) +
           ",\"bstHeight\":" + std::to_string(bst.getHeight()) +
           ",\"avlHeight\":" + std::to_string(avl.getHeight()) + "}";
}

std::string Library::findBook(long long isbn, int &status)
{
    int bstSteps = 0, avlSteps = 0;
    const Book *inBst = bst.search(isbn, bstSteps);
    const Book *inAvl = avl.search(isbn, avlSteps);

    std::string steps = ",\"bst\":{\"steps\":" + std::to_string(bstSteps) + "},\"avl\":{\"steps\":" +
                        std::to_string(avlSteps) + "}";
    if (inBst == nullptr || inAvl == nullptr)
    {
        status = 404;
        return "{\"ok\":true,\"found\":false,\"isbn\":\"" + std::to_string(isbn) + "\"" + steps + "}";
    }
    status = 200;
    return "{\"ok\":true,\"found\":true,\"book\":" + bookJson(*inBst) + steps + "}";
}

std::string Library::getBooks()
{
    int n = bst.countNodes();
    Book *books = new Book[n];
    bst.toArray(books);

    std::string json = "{\"ok\":true,\"count\":" + std::to_string(n) + ",\"books\":[";
    for (int i = 0; i < n; i++)
    {
        if (i > 0)
            json += ",";
        json += bookJson(books[i]);
    }
    delete[] books;
    return json + "]}";
}

std::string Library::getStats()
{
    int n = bst.countNodes();
    return "{\"ok\":true,\"total\":" + std::to_string(n) +
           ",\"inSync\":" + (n == avl.countNodes() ? "true" : "false") +
           ",\"bstHeight\":" + std::to_string(bst.getHeight()) +
           ",\"avlHeight\":" + std::to_string(avl.getHeight()) +
           ",\"idealHeight\":" + std::to_string(idealHeight(n)) +
           ",\"avlRootBalance\":" + std::to_string(avl.getRootBalance()) +
           ",\"avlWorstBalance\":" + std::to_string(avl.worstBalance()) +
           ",\"bstWorstBalance\":" + std::to_string(bst.worstBalance()) + "}";
}

std::string Library::getTree(bool useAvl)
{
    int height = useAvl ? avl.getHeight() : bst.getHeight();
    int nodes = useAvl ? avl.countNodes() : bst.countNodes();
    return "{\"ok\":true,\"height\":" + std::to_string(height) + ",\"nodes\":" + std::to_string(nodes) +
           ",\"root\":" + (useAvl ? avl.toJson() : bst.toJson()) + "}";
}

static std::string twoDecimals(double value)
{
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

std::string Library::compare(long long probeIsbn)
{
    int n = bst.countNodes();
    Book *books = new Book[n];
    bst.toArray(books);

    // Search every book in both trees and add up the comparison counters.
    long long bstTotal = 0, avlTotal = 0;
    int bstMax = 0, avlMax = 0;
    for (int i = 0; i < n; i++)
    {
        int s = 0;
        bst.search(books[i].isbn, s);
        bstTotal += s;
        if (s > bstMax)
            bstMax = s;
        avl.search(books[i].isbn, s);
        avlTotal += s;
        if (s > avlMax)
            avlMax = s;
    }
    delete[] books;

    int bstHeight = bst.getHeight();
    int avlHeight = avl.getHeight();
    std::string summary;
    if (n == 0)
        summary = "The catalogue is empty, so there is nothing to compare yet.";
    else if (bstHeight == avlHeight)
        summary = "Both trees have the same height.";
    else
        summary = "The AVL tree is shorter by " + std::to_string(bstHeight - avlHeight) + " levels.";

    std::string json = "{\"ok\":true,\"total\":" + std::to_string(n) +
                       ",\"idealHeight\":" + std::to_string(idealHeight(n)) +
                       ",\"summary\":\"" + summary + "\"" +
                       ",\"bst\":{\"height\":" + std::to_string(bstHeight) +
                       ",\"rootIsbn\":\"" + std::to_string(bst.rootIsbn()) + "\"" +
                       ",\"worstBalance\":" + std::to_string(bst.worstBalance()) +
                       ",\"avgSteps\":" + twoDecimals(n ? (double)bstTotal / n : 0) +
                       ",\"maxSteps\":" + std::to_string(bstMax) + "}" +
                       ",\"avl\":{\"height\":" + std::to_string(avlHeight) +
                       ",\"rootIsbn\":\"" + std::to_string(avl.rootIsbn()) + "\"" +
                       ",\"worstBalance\":" + std::to_string(avl.worstBalance()) +
                       ",\"avgSteps\":" + twoDecimals(n ? (double)avlTotal / n : 0) +
                       ",\"maxSteps\":" + std::to_string(avlMax) + "}";

    if (probeIsbn > 0)
    {
        int bs = 0, as = 0;
        bool inBst = bst.search(probeIsbn, bs) != nullptr;
        bool inAvl = avl.search(probeIsbn, as) != nullptr;
        json += ",\"probe\":{\"isbn\":\"" + std::to_string(probeIsbn) + "\",\"bstFound\":" + (inBst ? "true" : "false") +
                ",\"bstSteps\":" + std::to_string(bs) + ",\"avlFound\":" + (inAvl ? "true" : "false") +
                ",\"avlSteps\":" + std::to_string(as) + "}";
    }
    return json + "}";
}

std::string Library::recentLog()
{
    int shown = logCount < LOG_SIZE ? logCount : LOG_SIZE;
    std::string json = "{\"ok\":true,\"entries\":[";
    for (int i = 0; i < shown; i++)
    {
        int number = logCount - i; // newest first
        if (i > 0)
            json += ",";
        json += "\"#" + std::to_string(number) + " " + jsonEscape(logEntries[(number - 1) % LOG_SIZE]) + "\"";
    }
    return json + "]}";
}

// Seven books in increasing ISBN order: the worst case for a plain BST.
std::string Library::loadSample()
{
    const char *titles[7] = {"Data Structures in C++", "Algorithms Made Simple", "Database Systems",
                             "Operating Systems", "Computer Networks", "Discrete Mathematics",
                             "Software Engineering"};
    int added = 0;
    for (int i = 0; i < 7; i++)
    {
        Book b = {1001LL + i, titles[i], "Sample Author"};
        int steps = 0;
        if (bst.search(b.isbn, steps) == nullptr)
        {
            bst.insert(b);
            avl.insert(b);
            added++;
        }
    }
    record("Loaded sample data (" + std::to_string(added) + " books added in sorted order)");
    return "{\"ok\":true,\"added\":" + std::to_string(added) + "}";
}

std::string Library::clearAll()
{
    bst.clear();
    avl.clear();
    record("Cleared the catalogue");
    return "{\"ok\":true}";
}

// ======================================================================
// HTTP SERVER
// ======================================================================
// Reads one field from a flat JSON object, e.g. {"isbn":"1001","title":"X"}.
static bool readField(const std::string &body, const std::string &key, std::string &out)
{
    std::string pattern = "\"" + key + "\"";
    size_t pos = body.find(pattern);
    if (pos == std::string::npos)
        return false;
    pos = body.find(':', pos + pattern.size());
    if (pos == std::string::npos)
        return false;
    pos++;
    while (pos < body.size() && isspace((unsigned char)body[pos]))
        pos++;
    if (pos >= body.size())
        return false;

    out.clear();
    if (body[pos] == '"')
    {
        pos++;
        while (pos < body.size() && body[pos] != '"')
        {
            if (body[pos] == '\\' && pos + 1 < body.size())
                pos++;
            out += body[pos];
            pos++;
        }
        return pos < body.size();
    }
    while (pos < body.size() && body[pos] != ',' && body[pos] != '}' && !isspace((unsigned char)body[pos]))
        out += body[pos++];
    return !out.empty();
}

static std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a]))
        a++;
    while (b > a && isspace((unsigned char)s[b - 1]))
        b--;
    return s.substr(a, b - a);
}

static bool parseIsbn(const std::string &text, long long &isbn)
{
    if (text.empty() || text.size() > 18)
        return false;
    for (size_t i = 0; i < text.size(); i++)
        if (!isdigit((unsigned char)text[i]))
            return false;
    isbn = std::stoll(text);
    return true;
}

static void send(httplib::Response &res, int status, const std::string &json)
{
    res.status = status;
    res.set_content(json, "application/json");
}

static const char *BAD_ISBN =
    "{\"ok\":false,\"error\":\"ISBN must be a positive number (digits only, up to 18 digits).\"}";

#ifndef NO_MAIN
int main(int argc, char *argv[])
{
    std::string frontendDir = (argc > 1) ? argv[1] : "../frontend";
    int port = (argc > 2) ? std::atoi(argv[2]) : 8080;

    Library library;
    httplib::Server server;

    // Browsers keep several connections open at once. With a single worker thread, one idle
    // keep-alive connection blocked every other request for the whole keep-alive timeout (5 s).
    // So: a real thread pool for the sockets, and one mutex so the trees are still touched by
    // only one request at a time (every handler locks it; the work itself takes microseconds).
    std::mutex libraryLock;
    server.new_task_queue = []
    { return new httplib::ThreadPool(8); };
    server.set_tcp_nodelay(true);     // no Nagle / delayed-ACK stalls on small JSON replies
    server.set_keep_alive_timeout(2); // idle sockets release their worker sooner

    server.Post("/api/books", [&](const httplib::Request &req, httplib::Response &res)
                {
        std::lock_guard<std::mutex> lock(libraryLock);
        std::string isbnText, title, author;
        long long isbn = 0;
        if (!readField(req.body, "isbn", isbnText) || !parseIsbn(isbnText, isbn)) {
            send(res, 400, BAD_ISBN);
            return;
        }
        readField(req.body, "title", title);
        readField(req.body, "author", author);
        Book book = {isbn, trim(title), trim(author)};
        int status = 200;
        std::string json = library.addBook(book, status);
        send(res, status, json); });

    server.Get("/api/books", [&](const httplib::Request &, httplib::Response &res)
               { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.getBooks()); });

    server.Get(R"(/api/books/(\d+))", [&](const httplib::Request &req, httplib::Response &res)
               {
        std::lock_guard<std::mutex> lock(libraryLock);
        long long isbn = 0;
        if (!parseIsbn(req.matches[1], isbn)) { send(res, 400, BAD_ISBN); return; }
        int status = 200;
        std::string json = library.findBook(isbn, status);
        send(res, status, json); });

    server.Delete(R"(/api/books/(\d+))", [&](const httplib::Request &req, httplib::Response &res)
                  {
        std::lock_guard<std::mutex> lock(libraryLock);
        long long isbn = 0;
        if (!parseIsbn(req.matches[1], isbn)) { send(res, 400, BAD_ISBN); return; }
        int status = 200;
        std::string json = library.deleteBook(isbn, status);
        send(res, status, json); });

    server.Get("/api/stats", [&](const httplib::Request &, httplib::Response &res)
               { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.getStats()); });

    server.Get("/api/tree/bst", [&](const httplib::Request &, httplib::Response &res)
               { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.getTree(false)); });

    server.Get("/api/tree/avl", [&](const httplib::Request &, httplib::Response &res)
               { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.getTree(true)); });

    server.Get("/api/compare", [&](const httplib::Request &req, httplib::Response &res)
               {
        std::lock_guard<std::mutex> lock(libraryLock);
        long long probe = 0;
        if (req.has_param("isbn") && !parseIsbn(req.get_param_value("isbn"), probe)) {
            send(res, 400, BAD_ISBN);
            return;
        }
        send(res, 200, library.compare(probe)); });

    server.Get("/api/log", [&](const httplib::Request &, httplib::Response &res)
               { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.recentLog()); });

    server.Post("/api/sample", [&](const httplib::Request &, httplib::Response &res)
                { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.loadSample()); });

    server.Post("/api/clear", [&](const httplib::Request &, httplib::Response &res)
                { std::lock_guard<std::mutex> lock(libraryLock); send(res, 200, library.clearAll()); });

    server.set_exception_handler([](const httplib::Request &, httplib::Response &res, std::exception_ptr)
                                 { send(res, 500, "{\"ok\":false,\"error\":\"Unexpected server error.\"}"); });

    if (!server.set_mount_point("/", frontendDir))
    {
        std::cerr << "Frontend folder not found: " << frontendDir << "\n"
                  << "Run from the backend folder, or pass the path: library_server <frontend-dir> [port]\n";
        return 1;
    }

    std::cout << "Library Catalogue running at http://localhost:" << port << "\n";
    if (!server.listen("127.0.0.1", port))
    {
        std::cerr << "Could not start the server on port " << port << " (is it already in use?)\n";
        return 1;
    }
    return 0;
}
#endif