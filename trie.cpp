// trie.cpp - radix trie with linked-list children
#include "trie.h"
#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdlib>
using namespace std;

// ======================================================================
// Result helpers (shared by complete, suggest, tests and benchmarks)
// ======================================================================

bool isValidWord(const char* w) {
    int n = strlen(w);
    if (n < 1 || n > MAXLEN) return false;
    for (int i = 0; i < n; i++)
        if (w[i] < 'a' || w[i] > 'z') return false;
    return true;
}

// smaller distance wins, then higher frequency, then alphabetical order
bool matchBetter(const Match& a, const Match& b) {
    if (a.dist != b.dist) return a.dist < b.dist;
    if (a.freq != b.freq) return a.freq > b.freq;
    return strcmp(a.word, b.word) < 0;
}

// Insert one candidate into out[0..n) keeping only the best k, sorted best-first.
void offerMatch(Match out[], int& n, int k, const char* word, int freq, int dist) {
    // quick reject: list is full and this candidate is clearly worse than the last one
    if (n == k) {
        const Match& last = out[n - 1];
        if (dist > last.dist || (dist == last.dist && freq < last.freq)) return;
    }
    Match m;
    strcpy(m.word, word);
    m.freq = freq;
    m.dist = dist;

    int pos;
    if (n < k) {
        pos = n;
        n++;
    } else if (matchBetter(m, out[n - 1])) {
        pos = n - 1;                      // replace the worst one
    } else {
        return;
    }
    out[pos] = m;
    while (pos > 0 && matchBetter(out[pos], out[pos - 1])) {   // bubble up
        Match t = out[pos];
        out[pos] = out[pos - 1];
        out[pos - 1] = t;
        pos--;
    }
}

// ======================================================================
// Node helpers
// ======================================================================

// Build one node holding a COPY of the first len letters of s.
static Node* makeNode(const char* s, int len, int freq) {
    Node* n = new Node;
    n->label = new char[len + 1];
    for (int i = 0; i < len; i++) n->label[i] = s[i];
    n->label[len] = '\0';
    n->labelLen = len;
    n->freq = freq;
    n->firstChild = nullptr;
    n->nextSibling = nullptr;
    return n;
}

// How many letters at the start of label match the start of word?
static int commonLen(const char* label, int labelLen, const char* word) {
    int k = 0;
    while (k < labelLen && word[k] != '\0' && label[k] == word[k]) k++;
    return k;
}

static void freeSubtree(Node* n) {
    Node* c = n->firstChild;
    while (c != nullptr) {
        Node* next = c->nextSibling;
        freeSubtree(c);
        c = next;
    }
    delete[] n->label;
    delete n;
}

// Cut node c after k letters. The tail becomes c's only child:
//   before:  c("car", freq 5)
//   after :  c("ca", freq 0) -> rest("r", freq 5)
static void splitEdge(Node* c, int k) {
    Node* rest = makeNode(c->label + k, c->labelLen - k, c->freq);
    rest->firstChild = c->firstChild;

    char* head = new char[k + 1];
    for (int j = 0; j < k; j++) head[j] = c->label[j];
    head[k] = '\0';
    delete[] c->label;
    c->label = head;
    c->labelLen = k;
    c->freq = 0;
    c->firstChild = rest;
}

// p has exactly one child ch: glue them into one node (reverse of splitEdge).
//   before:  p("ca", freq 0) -> ch("re", freq 4)
//   after :  p("care", freq 4)
static void mergeWithChild(Node* p) {
    Node* ch = p->firstChild;
    int newLen = p->labelLen + ch->labelLen;
    char* nl = new char[newLen + 1];
    for (int j = 0; j < p->labelLen; j++) nl[j] = p->label[j];
    for (int j = 0; j < ch->labelLen; j++) nl[p->labelLen + j] = ch->label[j];
    nl[newLen] = '\0';

    delete[] p->label;
    p->label = nl;
    p->labelLen = newLen;
    p->freq = ch->freq;
    p->firstChild = ch->firstChild;   // p keeps its own nextSibling

    delete[] ch->label;
    delete ch;
}

// Node whose full path is exactly word (must end on a node boundary), else nullptr.
static Node* findNode(Node* root, const char* word) {
    int wlen = strlen(word);
    Node* cur = root;
    int i = 0;
    while (i < wlen) {
        Node* c = cur->firstChild;
        while (c != nullptr && c->label[0] < word[i]) c = c->nextSibling;
        if (c == nullptr || c->label[0] != word[i]) return nullptr;
        if (commonLen(c->label, c->labelLen, word + i) < c->labelLen) return nullptr;
        i += c->labelLen;
        cur = c;
    }
    return cur;
}

// ======================================================================
// Trie: construction, insert, lookup, bump, erase
// ======================================================================

Trie::Trie() { root = makeNode("", 0, 0); }
Trie::~Trie() { freeSubtree(root); }

bool Trie::insert(const char* word, int freq) {
    if (!isValidWord(word) || freq <= 0) return false;
    int wlen = strlen(word);
    Node* cur = root;       // node whose children we are searching
    int i = 0;              // how many letters of word are already matched

    while (true) {
        // 1. find the first child whose first letter is >= word[i]
        Node* prev = nullptr;
        Node* c = cur->firstChild;
        while (c != nullptr && c->label[0] < word[i]) {
            prev = c;
            c = c->nextSibling;
        }

        // 2. no child starts with word[i]: add a leaf in sorted position
        if (c == nullptr || c->label[0] != word[i]) {
            Node* leaf = makeNode(word + i, wlen - i, freq);
            leaf->nextSibling = c;
            if (prev == nullptr) cur->firstChild = leaf;
            else                 prev->nextSibling = leaf;
            return true;
        }

        // 3. a child matches the first letter: how far does it match?
        int k = commonLen(c->label, c->labelLen, word + i);
        if (k < c->labelLen) splitEdge(c, k);

        // 4. c's label now fully matches the next k letters of word
        i += k;
        if (i == wlen) {
            c->freq = freq;
            return true;
        }
        cur = c;
    }
}

int Trie::getFreq(const char* word) const {
    if (!isValidWord(word)) return 0;
    const Node* n = findNode(root, word);
    return (n != nullptr) ? n->freq : 0;
}

bool Trie::contains(const char* word) const { return getFreq(word) > 0; }

bool Trie::bump(const char* word) {
    if (!isValidWord(word)) return false;
    Node* n = findNode(root, word);
    if (n == nullptr || n->freq == 0) return false;
    n->freq++;
    return true;
}

bool Trie::erase(const char* word) {
    if (!isValidWord(word)) return false;
    int wlen = strlen(word);

    // walk down, remembering the node (n), its parent and its left sibling (prev)
    Node* parent = nullptr;
    Node* prev = nullptr;
    Node* n = nullptr;
    Node* cur = root;
    int i = 0;
    while (i < wlen) {
        Node* pv = nullptr;
        Node* c = cur->firstChild;
        while (c != nullptr && c->label[0] < word[i]) {
            pv = c;
            c = c->nextSibling;
        }
        if (c == nullptr || c->label[0] != word[i]) return false;
        if (commonLen(c->label, c->labelLen, word + i) < c->labelLen) return false;
        parent = cur;
        prev = pv;
        n = c;
        i += c->labelLen;
        cur = c;
    }
    if (n == nullptr || n->freq == 0) return false;

    n->freq = 0;   // no longer a word

    if (n->firstChild == nullptr) {
        // leaf: remove it from the parent's child list
        if (prev == nullptr) parent->firstChild = n->nextSibling;
        else                 prev->nextSibling = n->nextSibling;
        delete[] n->label;
        delete n;
        // the parent may now be a non-word with a single child: merge them
        if (parent != root && parent->freq == 0 &&
            parent->firstChild != nullptr && parent->firstChild->nextSibling == nullptr)
            mergeWithChild(parent);
    } else if (n->firstChild->nextSibling == nullptr) {
        // non-word with exactly one child: merge them
        mergeWithChild(n);
    }
    // else: 2+ children, it stays as a branch point
    return true;
}

// ======================================================================
// complete(prefix, k)
// ======================================================================

// DFS over the subtree of n. buf holds the word spelled so far (length blen).
static void collect(const Node* n, char* buf, int blen, int k, Match out[], int& cnt) {
    if (n->freq > 0) offerMatch(out, cnt, k, buf, n->freq, 0);
    for (const Node* c = n->firstChild; c != nullptr; c = c->nextSibling) {
        for (int j = 0; j < c->labelLen; j++) buf[blen + j] = c->label[j];
        buf[blen + c->labelLen] = '\0';
        collect(c, buf, blen + c->labelLen, k, out, cnt);
    }
}

int Trie::complete(const char* prefix, int k, Match out[]) const {
    int plen = strlen(prefix);
    if (k <= 0 || (plen > 0 && !isValidWord(prefix))) return 0;

    char buf[MAXLEN + 2];
    buf[0] = '\0';
    int blen = 0;
    int i = 0;                       // letters of prefix matched so far
    const Node* start = root;

    while (i < plen) {
        const Node* c = start->firstChild;
        while (c != nullptr && c->label[0] < prefix[i]) c = c->nextSibling;
        if (c == nullptr || c->label[0] != prefix[i]) return 0;

        int m = commonLen(c->label, c->labelLen, prefix + i);
        // mismatch inside the label before the prefix ended: nothing matches
        if (m < c->labelLen && i + m < plen) return 0;

        // either the whole label matched, or the prefix ended in the middle of it
        for (int j = 0; j < c->labelLen; j++) buf[blen + j] = c->label[j];
        blen += c->labelLen;
        buf[blen] = '\0';
        i += m;
        start = c;
    }

    int cnt = 0;
    collect(start, buf, blen, k, out, cnt);
    return cnt;
}

// ======================================================================
// suggest(typo, maxEdits, k)  - Levenshtein DFS, one DP row per letter
// ======================================================================

// cur = DP row after adding letter ch at the given depth, computed from prev row.
// row[j] = edit distance between (word so far) and the first j letters of typo.
static void computeRow(const int* prev, int* cur, char ch, const char* typo, int tlen, int depth) {
    cur[0] = depth;
    for (int j = 1; j <= tlen; j++) {
        int cost = (typo[j - 1] == ch) ? 0 : 1;
        int best = prev[j - 1] + cost;                  // match / substitute
        if (prev[j] + 1 < best) best = prev[j] + 1;     // ch is an extra letter
        if (cur[j - 1] + 1 < best) best = cur[j - 1] + 1;  // typo letter is missing
        cur[j] = best;
    }
}

// rows[d] is the DP row for the first d letters of the current path.
// n's label has already been consumed: buf holds depth letters, rows[depth] is valid.
static void walk(const Node* n, int depth, char* buf, const char* typo, int tlen,
                 int maxEdits, int k, Match out[], int& cnt, int (*rows)[MAXLEN + 1]) {
    buf[depth] = '\0';
    if (n->freq > 0 && rows[depth][tlen] <= maxEdits)
        offerMatch(out, cnt, k, buf, n->freq, rows[depth][tlen]);

    for (const Node* c = n->firstChild; c != nullptr; c = c->nextSibling) {
        int d = depth;
        bool alive = true;
        for (int j = 0; j < c->labelLen && alive; j++) {
            buf[d] = c->label[j];
            computeRow(rows[d], rows[d + 1], c->label[j], typo, tlen, d + 1);
            d++;
            int mn = rows[d][0];                         // smallest value in the row
            for (int t = 1; t <= tlen; t++)
                if (rows[d][t] < mn) mn = rows[d][t];
            if (mn > maxEdits) alive = false;            // prune this whole subtree
        }
        if (alive) walk(c, d, buf, typo, tlen, maxEdits, k, out, cnt, rows);
    }
}

int Trie::suggest(const char* typo, int maxEdits, int k, Match out[]) const {
    if (k <= 0 || maxEdits < 0 || !isValidWord(typo)) return 0;
    int tlen = strlen(typo);

    int rows[MAXLEN + 2][MAXLEN + 1];
    for (int j = 0; j <= tlen; j++) rows[0][j] = j;     // empty word vs typo prefix

    char buf[MAXLEN + 2];
    int cnt = 0;
    walk(root, 0, buf, typo, tlen, maxEdits, k, out, cnt, rows);
    return cnt;
}

// ======================================================================
// Loading, statistics, invariant checks, printing
// ======================================================================

int Trie::loadFile(const char* path) {
    ifstream in(path);
    if (!in) return -1;
    char line[256];
    int loaded = 0;
    while (in.getline(line, 256)) {
        int i = 0;
        while (line[i] == ' ' || line[i] == '\t') i++;
        char word[MAXLEN + 2];
        int w = 0;
        while (line[i] != '\0' && line[i] != ' ' && line[i] != '\t' &&
               line[i] != '\r' && w < MAXLEN + 1) {
            char ch = line[i];
            if (ch >= 'A' && ch <= 'Z') ch = ch - 'A' + 'a';
            word[w++] = ch;
            i++;
        }
        word[w] = '\0';
        while (line[i] == ' ' || line[i] == '\t') i++;
        int freq = atoi(line + i);
        if (freq <= 0) freq = 1;
        if (insert(word, freq)) loaded++;
    }
    return loaded;
}

static void stats(const Node* n, int& nodes, int& words, long long& bytes) {
    nodes++;
    if (n->freq > 0) words++;
    bytes += (long long)sizeof(Node) + n->labelLen + 1;
    for (const Node* c = n->firstChild; c != nullptr; c = c->nextSibling)
        stats(c, nodes, words, bytes);
}

int Trie::wordCount() const {
    int nodes = 0, words = 0;
    long long bytes = 0;
    stats(root, nodes, words, bytes);
    return words;
}

int Trie::nodeCount() const {
    int nodes = 0, words = 0;
    long long bytes = 0;
    stats(root, nodes, words, bytes);
    return nodes - 1;
}

long long Trie::memoryBytes() const {
    int nodes = 0, words = 0;
    long long bytes = 0;
    stats(root, nodes, words, bytes);
    return bytes;
}

static bool check(const Node* n, bool isRoot) {
    if (isRoot) {
        if (n->labelLen != 0 || n->freq != 0) return false;
    } else {
        if (n->labelLen < 1 || (int)strlen(n->label) != n->labelLen) return false;
        for (int i = 0; i < n->labelLen; i++)
            if (n->label[i] < 'a' || n->label[i] > 'z') return false;
        if (n->freq < 0) return false;
    }
    int kids = 0;
    char last = '\0';
    for (const Node* c = n->firstChild; c != nullptr; c = c->nextSibling) {
        if (c->labelLen < 1) return false;
        // sorted by first letter and all first letters different
        if (kids > 0 && c->label[0] <= last) return false;
        last = c->label[0];
        kids++;
        if (!check(c, false)) return false;
    }
    // a non-root, non-word node must be a real branch point
    if (!isRoot && n->freq == 0 && kids < 2) return false;
    return true;
}

bool Trie::checkInvariants() const { return check(root, true); }

// Draws the tree with branch lines. prefix holds the "|   " / "    " columns of the
// ancestors (plen characters long); the last child of a node gets "`-- ".
static void printNode(const Node* n, char* prefix, int plen) {
    for (const Node* c = n->firstChild; c != nullptr; c = c->nextSibling) {
        bool last = (c->nextSibling == nullptr);
        cout << prefix << (last ? "`-- " : "|-- ") << c->label;
        if (c->freq > 0) cout << " (" << c->freq << ")";
        cout << "\n";

        const char* ext = last ? "    " : "|   ";     // column for this child's own children
        for (int i = 0; i < 4; i++) prefix[plen + i] = ext[i];
        prefix[plen + 4] = '\0';
        printNode(c, prefix, plen + 4);
        prefix[plen] = '\0';                          // undo before the next sibling
    }
}

void Trie::print() const {
    char prefix[4 * MAXLEN + 8];
    prefix[0] = '\0';
    cout << "(root)\n";
    printNode(root, prefix, 0);
}