#include <httplib.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>

using namespace std;

struct Book
{
    long long isbn;
    string title;
    string author;
};

inline string jsonEscape(const string &s)
{
    string out;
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

inline string bookJson(const Book &b)
{
    return "{\"isbn\":\"" + to_string(b.isbn) + "\",\"title\":\"" + jsonEscape(b.title) +
           "\",\"author\":\"" + jsonEscape(b.author) + "\"}";
}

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

    bool insert(const Book &book);
    const Book *search(long long isbn, int &steps) const;
    bool remove(long long isbn);
    int toArray(Book *out) const;
    int getHeight() const;
    int countNodes() const;
    int worstBalance() const;
    long long rootIsbn() const;
    string toJson() const;
    void clear();

    string lastDeleteCase;

private:
    BSTNode *root;

    static void destroy(BSTNode *node);
    static BSTNode *insertNode(BSTNode *node, const Book &book, bool &added);
    BSTNode *removeNode(BSTNode *node, long long isbn, bool &removed);
    static void fillArray(BSTNode *node, Book *out, int &index);
    static int height(BSTNode *node);
    static int count(BSTNode *node);
    static int checkBalance(BSTNode *node, int &worst);
    static string nodeJson(BSTNode *node);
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
    return node;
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

        BSTNode *successor = node->right;
        while (successor->left != nullptr)
            successor = successor->left;
        node->data = successor->data;
        bool ignored = false;
        node->right = removeNode(node->right, successor->data.isbn, ignored);
        lastDeleteCase = "two children";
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

string BST::nodeJson(BSTNode *node)
{
    if (node == nullptr)
        return "null";
    return "{\"isbn\":\"" + to_string(node->data.isbn) + "\",\"title\":\"" +
           jsonEscape(node->data.title) + "\",\"left\":" + nodeJson(node->left) +
           ",\"right\":" + nodeJson(node->right) + "}";
}

string BST::toJson() const { return nodeJson(root); }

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

    bool insert(const Book &book);
    const Book *search(long long isbn, int &steps) const;
    bool remove(long long isbn);
    int toArray(Book *out) const;
    int getHeight() const;
    int countNodes() const;
    int getRootBalance() const;
    int worstBalance() const;
    long long rootIsbn() const;
    string toJson() const;
    void clear();

    string lastRotations;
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
    static string nodeJson(AVLNode *node);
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
    lastRotations += string(kind) + " at " + to_string(node->data.isbn);
    lastRotationCount++;
}

AVLNode *AVL::rebalance(AVLNode *node)
{
    updateHeight(node);
    int balance = getBalance(node);

    if (balance > 1)
    {
        if (getBalance(node->left) < 0)
        {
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
    {
        if (getBalance(node->right) > 0)
        {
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
        {
            AVLNode *child = (node->left != nullptr) ? node->left : node->right;
            delete node;
            return child;
        }
        AVLNode *successor = node->right;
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

string AVL::nodeJson(AVLNode *node)
{
    if (node == nullptr)
        return "null";
    return "{\"isbn\":\"" + to_string(node->data.isbn) + "\",\"title\":\"" +
           jsonEscape(node->data.title) + "\",\"height\":" + to_string(node->height) +
           ",\"balance\":" + to_string(getBalance(node)) +
           ",\"left\":" + nodeJson(node->left) + ",\"right\":" + nodeJson(node->right) + "}";
}

string AVL::toJson() const { return nodeJson(root); }

class Library
{
public:
    Library();

    string addBook(const Book &book, int &status);
    string deleteBook(long long isbn, int &status);
    string findBook(long long isbn, int &status);
    string getBooks();
    string getStats();
    string getTree(bool avl);
    string compare(long long probeIsbn);
    string recentLog();
    string loadSample();
    string clearAll();

private:
    static const int LOG_SIZE = 20;

    BST bst;
    AVL avl;
    string logEntries[LOG_SIZE];
    int logCount;

    void record(const string &text);
    static string error(const string &message);
    static int idealHeight(int n);
};

Library::Library() : logCount(0) {}

string Library::error(const string &message)
{
    return "{\"ok\":false,\"error\":\"" + jsonEscape(message) + "\"}";
}

void Library::record(const string &text)
{
    logEntries[logCount % LOG_SIZE] = text;
    logCount++;
}

int Library::idealHeight(int n)
{
    int h = 0;
    while (((1LL << h) - 1) < n)
        h++;
    return h;
}

string Library::addBook(const Book &book, int &status)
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
        return error("A book with ISBN " + to_string(book.isbn) + " already exists.");
    }

    bst.insert(book);
    avl.insert(book);

    string rotations = avl.lastRotations.empty() ? "none" : avl.lastRotations;
    record("Added " + to_string(book.isbn) + " (AVL rotations: " + rotations + ")");
    status = 201;
    return "{\"ok\":true,\"book\":" + bookJson(book) + ",\"avlRotations\":\"" + jsonEscape(avl.lastRotations) +
           "\",\"rotationCount\":" + to_string(avl.lastRotationCount) +
           ",\"bstHeight\":" + to_string(bst.getHeight()) +
           ",\"avlHeight\":" + to_string(avl.getHeight()) + "}";
}

string Library::deleteBook(long long isbn, int &status)
{
    int steps = 0;
    const Book *found = bst.search(isbn, steps);
    if (found == nullptr)
    {
        status = 404;
        return error("No book with ISBN " + to_string(isbn) + " in the catalogue.");
    }
    Book removed = *found;

    bst.remove(isbn);
    avl.remove(isbn);

    string rotations = avl.lastRotations.empty() ? "none" : avl.lastRotations;
    record("Deleted " + to_string(isbn) + " (BST case: " + bst.lastDeleteCase + ", AVL rotations: " + rotations + ")");
    status = 200;
    return "{\"ok\":true,\"book\":" + bookJson(removed) + ",\"bstCase\":\"" + bst.lastDeleteCase +
           "\",\"avlRotations\":\"" + jsonEscape(avl.lastRotations) +
           "\",\"rotationCount\":" + to_string(avl.lastRotationCount) +
           ",\"bstHeight\":" + to_string(bst.getHeight()) +
           ",\"avlHeight\":" + to_string(avl.getHeight()) + "}";
}

string Library::findBook(long long isbn, int &status)
{
    int bstSteps = 0, avlSteps = 0;
    const Book *inBst = bst.search(isbn, bstSteps);
    const Book *inAvl = avl.search(isbn, avlSteps);

    string steps = ",\"bst\":{\"steps\":" + to_string(bstSteps) + "},\"avl\":{\"steps\":" +
                   to_string(avlSteps) + "}";
    if (inBst == nullptr || inAvl == nullptr)
    {
        status = 404;
        return "{\"ok\":true,\"found\":false,\"isbn\":\"" + to_string(isbn) + "\"" + steps + "}";
    }
    status = 200;
    return "{\"ok\":true,\"found\":true,\"book\":" + bookJson(*inBst) + steps + "}";
}

string Library::getBooks()
{
    int n = bst.countNodes();
    Book *books = new Book[n];
    bst.toArray(books);

    string json = "{\"ok\":true,\"count\":" + to_string(n) + ",\"books\":[";
    for (int i = 0; i < n; i++)
    {
        if (i > 0)
            json += ",";
        json += bookJson(books[i]);
    }
    delete[] books;
    return json + "]}";
}

string Library::getStats()
{
    int n = bst.countNodes();
    return "{\"ok\":true,\"total\":" + to_string(n) +
           ",\"inSync\":" + (n == avl.countNodes() ? "true" : "false") +
           ",\"bstHeight\":" + to_string(bst.getHeight()) +
           ",\"avlHeight\":" + to_string(avl.getHeight()) +
           ",\"idealHeight\":" + to_string(idealHeight(n)) +
           ",\"avlRootBalance\":" + to_string(avl.getRootBalance()) +
           ",\"avlWorstBalance\":" + to_string(avl.worstBalance()) +
           ",\"bstWorstBalance\":" + to_string(bst.worstBalance()) + "}";
}

string Library::getTree(bool useAvl)
{
    int height = useAvl ? avl.getHeight() : bst.getHeight();
    int nodes = useAvl ? avl.countNodes() : bst.countNodes();
    return "{\"ok\":true,\"height\":" + to_string(height) + ",\"nodes\":" + to_string(nodes) +
           ",\"root\":" + (useAvl ? avl.toJson() : bst.toJson()) + "}";
}

static string twoDecimals(double value)
{
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

string Library::compare(long long probeIsbn)
{
    int n = bst.countNodes();
    Book *books = new Book[n];
    bst.toArray(books);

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
    string summary;
    if (n == 0)
        summary = "The catalogue is empty, so there is nothing to compare yet.";
    else if (bstHeight == avlHeight)
        summary = "Both trees have the same height.";
    else
        summary = "The AVL tree is shorter by " + to_string(bstHeight - avlHeight) + " levels.";

    string json = "{\"ok\":true,\"total\":" + to_string(n) +
                  ",\"idealHeight\":" + to_string(idealHeight(n)) +
                  ",\"summary\":\"" + summary + "\"" +
                  ",\"bst\":{\"height\":" + to_string(bstHeight) +
                  ",\"rootIsbn\":\"" + to_string(bst.rootIsbn()) + "\"" +
                  ",\"worstBalance\":" + to_string(bst.worstBalance()) +
                  ",\"avgSteps\":" + twoDecimals(n ? (double)bstTotal / n : 0) +
                  ",\"maxSteps\":" + to_string(bstMax) + "}" +
                  ",\"avl\":{\"height\":" + to_string(avlHeight) +
                  ",\"rootIsbn\":\"" + to_string(avl.rootIsbn()) + "\"" +
                  ",\"worstBalance\":" + to_string(avl.worstBalance()) +
                  ",\"avgSteps\":" + twoDecimals(n ? (double)avlTotal / n : 0) +
                  ",\"maxSteps\":" + to_string(avlMax) + "}";

    if (probeIsbn > 0)
    {
        int bs = 0, as = 0;
        bool inBst = bst.search(probeIsbn, bs) != nullptr;
        bool inAvl = avl.search(probeIsbn, as) != nullptr;
        json += ",\"probe\":{\"isbn\":\"" + to_string(probeIsbn) + "\",\"bstFound\":" + (inBst ? "true" : "false") +
                ",\"bstSteps\":" + to_string(bs) + ",\"avlFound\":" + (inAvl ? "true" : "false") +
                ",\"avlSteps\":" + to_string(as) + "}";
    }
    return json + "}";
}

string Library::recentLog()
{
    int shown = logCount < LOG_SIZE ? logCount : LOG_SIZE;
    string json = "{\"ok\":true,\"entries\":[";
    for (int i = 0; i < shown; i++)
    {
        int number = logCount - i;
        if (i > 0)
            json += ",";
        json += "\"#" + to_string(number) + " " + jsonEscape(logEntries[(number - 1) % LOG_SIZE]) + "\"";
    }
    return json + "]}";
}

string Library::loadSample()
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
    record("Loaded sample data (" + to_string(added) + " books added in sorted order)");
    return "{\"ok\":true,\"added\":" + to_string(added) + "}";
}

string Library::clearAll()
{
    bst.clear();
    avl.clear();
    record("Cleared the catalogue");
    return "{\"ok\":true}";
}

static bool readField(const string &body, const string &key, string &out)
{
    string pattern = "\"" + key + "\"";
    size_t pos = body.find(pattern);
    if (pos == string::npos)
        return false;
    pos = body.find(':', pos + pattern.size());
    if (pos == string::npos)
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

static string trim(const string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a]))
        a++;
    while (b > a && isspace((unsigned char)s[b - 1]))
        b--;
    return s.substr(a, b - a);
}

static bool parseIsbn(const string &text, long long &isbn)
{
    if (text.empty() || text.size() > 18)
        return false;
    for (size_t i = 0; i < text.size(); i++)
        if (!isdigit((unsigned char)text[i]))
            return false;
    isbn = stoll(text);
    return true;
}

static void send(httplib::Response &res, int status, const string &json)
{
    res.status = status;
    res.set_content(json, "application/json");
}

static const char *BAD_ISBN =
    "{\"ok\":false,\"error\":\"ISBN must be a positive number (digits only, up to 18 digits).\"}";

#ifndef NO_MAIN
int main(int argc, char *argv[])
{
    string frontendDir = (argc > 1) ? argv[1] : "../frontend";
    int port = (argc > 2) ? atoi(argv[2]) : 8080;

    Library library;
    httplib::Server server;

    mutex libraryLock;
    server.new_task_queue = []
    { return new httplib::ThreadPool(8); };
    server.set_tcp_nodelay(true);
    server.set_keep_alive_timeout(2);

    server.Post("/api/books", [&](const httplib::Request &req, httplib::Response &res)
                {
        lock_guard<mutex> lock(libraryLock);
        string isbnText, title, author;
        long long isbn = 0;
        if (!readField(req.body, "isbn", isbnText) || !parseIsbn(isbnText, isbn)) {
            send(res, 400, BAD_ISBN);
            return;
        }
        readField(req.body, "title", title);
        readField(req.body, "author", author);
        Book book = {isbn, trim(title), trim(author)};
        int status = 200;
        string json = library.addBook(book, status);
        send(res, status, json); });

    server.Get("/api/books", [&](const httplib::Request &, httplib::Response &res)
               { lock_guard<mutex> lock(libraryLock); send(res, 200, library.getBooks()); });

    server.Get(R"(/api/books/(\d+))", [&](const httplib::Request &req, httplib::Response &res)
               {
        lock_guard<mutex> lock(libraryLock);
        long long isbn = 0;
        if (!parseIsbn(req.matches[1], isbn)) { send(res, 400, BAD_ISBN); return; }
        int status = 200;
        string json = library.findBook(isbn, status);
        send(res, status, json); });

    server.Delete(R"(/api/books/(\d+))", [&](const httplib::Request &req, httplib::Response &res)
                  {
        lock_guard<mutex> lock(libraryLock);
        long long isbn = 0;
        if (!parseIsbn(req.matches[1], isbn)) { send(res, 400, BAD_ISBN); return; }
        int status = 200;
        string json = library.deleteBook(isbn, status);
        send(res, status, json); });

    server.Get("/api/stats", [&](const httplib::Request &, httplib::Response &res)
               { lock_guard<mutex> lock(libraryLock); send(res, 200, library.getStats()); });

    server.Get("/api/tree/bst", [&](const httplib::Request &, httplib::Response &res)
               { lock_guard<mutex> lock(libraryLock); send(res, 200, library.getTree(false)); });

    server.Get("/api/tree/avl", [&](const httplib::Request &, httplib::Response &res)
               { lock_guard<mutex> lock(libraryLock); send(res, 200, library.getTree(true)); });

    server.Get("/api/compare", [&](const httplib::Request &req, httplib::Response &res)
               {
        lock_guard<mutex> lock(libraryLock);
        long long probe = 0;
        if (req.has_param("isbn") && !parseIsbn(req.get_param_value("isbn"), probe)) {
            send(res, 400, BAD_ISBN);
            return;
        }
        send(res, 200, library.compare(probe)); });

    server.Get("/api/log", [&](const httplib::Request &, httplib::Response &res)
               { lock_guard<mutex> lock(libraryLock); send(res, 200, library.recentLog()); });

    server.Post("/api/sample", [&](const httplib::Request &, httplib::Response &res)
                { lock_guard<mutex> lock(libraryLock); send(res, 200, library.loadSample()); });

    server.Post("/api/clear", [&](const httplib::Request &, httplib::Response &res)
                { lock_guard<mutex> lock(libraryLock); send(res, 200, library.clearAll()); });

    server.set_exception_handler([](const httplib::Request &, httplib::Response &res, exception_ptr)
                                 { send(res, 500, "{\"ok\":false,\"error\":\"Unexpected server error.\"}"); });

    if (!server.set_mount_point("/", frontendDir))
    {
        cerr << "Frontend folder not found: " << frontendDir << "\n"
             << "Run from the backend folder, or pass the path: library_server <frontend-dir> [port]\n";
        return 1;
    }

    cout << "Library Catalogue running at http://localhost:" << port << "\n";
    if (!server.listen("127.0.0.1", port))
    {
        cerr << "Could not start the server on port " << port << " (is it already in use?)\n";
        return 1;
    }
    return 0;
}
#endif