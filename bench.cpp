// bench.cpp - compares three structures on the same words:
//   (1) our radix trie            (trie.h / trie.cpp)
//   (2) a naive 26-pointer trie   (defined below)
//   (3) a sorted array of char* with binary search (defined below)
//
// Build: g++ -std=c++11 -O2 -Wall -Wextra bench.cpp trie.cpp -o bench
// Run  : ./bench              (generated words, 3 sizes)
//        ./bench words.txt    (your own word list, one word per line)
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include "trie.h"
using namespace std;

struct Entry { char* w; int f; };

static unsigned int seed = 2024;
static unsigned int rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }

static char* dupStr(const char* s) {
    char* p = new char[strlen(s) + 1];
    strcpy(p, s);
    return p;
}

// pronounceable fake words: 2 to 5 syllables, each consonant + vowel (+ maybe a consonant)
static void genWord(char* out) {
    const char* cons = "bcdfghklmnprstvwz";   // 17 letters
    const char* vow = "aeiou";
    int syl = 2 + rnd() % 4;
    int n = 0;
    for (int s = 0; s < syl; s++) {
        out[n++] = cons[rnd() % 17];
        out[n++] = vow[rnd() % 5];
        if (rnd() % 3 == 0) out[n++] = cons[rnd() % 17];
    }
    out[n] = '\0';
}

static void msort(Entry* a, Entry* tmp, int lo, int hi) {   // merge sort on [lo, hi)
    if (hi - lo < 2) return;
    int mid = (lo + hi) / 2;
    msort(a, tmp, lo, mid);
    msort(a, tmp, mid, hi);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (strcmp(a[i].w, a[j].w) <= 0) tmp[k++] = a[i++];
        else                             tmp[k++] = a[j++];
    }
    while (i < mid) tmp[k++] = a[i++];
    while (j < hi)  tmp[k++] = a[j++];
    for (k = lo; k < hi; k++) a[k] = tmp[k];
}

// a is sorted: keep the first of each equal run, free the others. Returns new length.
static int dedupe(Entry* a, int n) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        if (m > 0 && strcmp(a[m - 1].w, a[i].w) == 0) delete[] a[i].w;
        else a[m++] = a[i];
    }
    return m;
}

static int editDist(const char* a, const char* b) {
    int la = strlen(a), lb = strlen(b);
    int prev[MAXLEN + 2], cur[MAXLEN + 2];
    for (int j = 0; j <= lb; j++) prev[j] = j;
    for (int i = 1; i <= la; i++) {
        cur[0] = i;
        for (int j = 1; j <= lb; j++) {
            int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            int best = prev[j - 1] + cost;
            if (prev[j] + 1 < best) best = prev[j] + 1;
            if (cur[j - 1] + 1 < best) best = cur[j - 1] + 1;
            cur[j] = best;
        }
        for (int j = 0; j <= lb; j++) prev[j] = cur[j];
    }
    return prev[lb];
}

// ------------------------------------------------------------ naive 26-pointer trie

struct NNode { NNode* kid[26]; int freq; };
static long long nnodes = 0;

static NNode* nnew() {
    NNode* n = new NNode;
    for (int i = 0; i < 26; i++) n->kid[i] = nullptr;
    n->freq = 0;
    nnodes++;
    return n;
}
static void ninsert(NNode* root, const char* w, int f) {
    NNode* c = root;
    for (; *w; w++) {
        int x = *w - 'a';
        if (c->kid[x] == nullptr) c->kid[x] = nnew();
        c = c->kid[x];
    }
    c->freq = f;
}
static int nget(const NNode* root, const char* w) {
    const NNode* c = root;
    for (; *w && c != nullptr; w++) c = c->kid[*w - 'a'];
    return c != nullptr ? c->freq : 0;
}
static void ncollect(const NNode* n, char* buf, int blen, int k, Match out[], int& cnt) {
    buf[blen] = '\0';
    if (n->freq > 0) offerMatch(out, cnt, k, buf, n->freq, 0);
    for (int x = 0; x < 26; x++)
        if (n->kid[x] != nullptr) {
            buf[blen] = 'a' + x;
            ncollect(n->kid[x], buf, blen + 1, k, out, cnt);
        }
}
static int ncomplete(const NNode* root, const char* prefix, int k, Match out[]) {
    char buf[MAXLEN + 2];
    const NNode* c = root;
    int plen = strlen(prefix);
    for (int i = 0; i < plen; i++) {
        c = c->kid[prefix[i] - 'a'];
        if (c == nullptr) return 0;
        buf[i] = prefix[i];
    }
    int cnt = 0;
    ncollect(c, buf, plen, k, out, cnt);
    return cnt;
}
static void nfree(NNode* n) {
    for (int x = 0; x < 26; x++)
        if (n->kid[x] != nullptr) nfree(n->kid[x]);
    delete n;
}

// ------------------------------------------------------------ sorted array baseline

static int lowerBound(const Entry* a, int n, const char* key) {   // first index with a[i] >= key
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (strcmp(a[mid].w, key) < 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}
static int afind(const Entry* a, int n, const char* key) {
    int i = lowerBound(a, n, key);
    return (i < n && strcmp(a[i].w, key) == 0) ? a[i].f : 0;
}
static int acomplete(const Entry* a, int n, const char* prefix, int k, Match out[]) {
    int plen = strlen(prefix), cnt = 0;
    for (int i = lowerBound(a, n, prefix); i < n && strncmp(a[i].w, prefix, plen) == 0; i++)
        offerMatch(out, cnt, k, a[i].w, a[i].f, 0);
    return cnt;
}
static int asuggest(const Entry* a, int n, const char* typo, int maxEdits, int k, Match out[]) {
    int cnt = 0;
    for (int i = 0; i < n; i++) {
        int d = editDist(a[i].w, typo);
        if (d <= maxEdits) offerMatch(out, cnt, k, a[i].w, a[i].f, d);
    }
    return cnt;
}

// ------------------------------------------------------------ timing helpers

static double msSince(clock_t c0) { return (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC; }
static double usPer(clock_t c0, long long ops) {
    return (double)(clock() - c0) * 1e6 / CLOCKS_PER_SEC / (double)ops;
}

static bool sameLists(const Match* a, int na, const Match* b, int nb) {
    if (na != nb) return false;
    for (int i = 0; i < na; i++)
        if (strcmp(a[i].word, b[i].word) != 0 || a[i].freq != b[i].freq || a[i].dist != b[i].dist)
            return false;
    return true;
}

static volatile long long sink = 0;     // stops the compiler from deleting the loops

// all[0..n) are raw words (maybe duplicates). Takes ownership of everything.
static void runBench(Entry* all, int n) {
    Entry* tmp = new Entry[n];
    msort(all, tmp, 0, n);
    int m = dedupe(all, n);
    delete[] tmp;

    // insertion order = shuffled
    Entry* shuf = new Entry[m];
    for (int i = 0; i < m; i++) shuf[i] = all[i];
    for (int i = m - 1; i > 0; i--) {
        int j = rnd() % (i + 1);
        Entry t = shuf[i]; shuf[i] = shuf[j]; shuf[j] = t;
    }

    // ---- build all three ----
    Trie radix;
    clock_t c0 = clock();
    for (int i = 0; i < m; i++) radix.insert(shuf[i].w, shuf[i].f);
    double buildRadix = msSince(c0);

    NNode* nroot = nnew();
    nnodes = 1;
    c0 = clock();
    for (int i = 0; i < m; i++) ninsert(nroot, shuf[i].w, shuf[i].f);
    double buildNaive = msSince(c0);

    Entry* arr = new Entry[m];
    Entry* tmp2 = new Entry[m];
    for (int i = 0; i < m; i++) arr[i] = shuf[i];
    c0 = clock();
    msort(arr, tmp2, 0, m);
    double buildArr = msSince(c0);
    delete[] tmp2;

    // ---- memory (payload, and a rough figure with ~16 bytes malloc overhead per allocation) ----
    long long radixNodes = radix.nodeCount() + 1;
    long long radixBytes = radix.memoryBytes();
    long long radixAlloc = radixBytes + 16 * 2 * radixNodes;
    long long naiveBytes = nnodes * (long long)sizeof(NNode);
    long long naiveAlloc = naiveBytes + 16 * nnodes;
    long long arrBytes = (long long)m * sizeof(Entry);
    for (int i = 0; i < m; i++) arrBytes += strlen(arr[i].w) + 1;
    long long arrAlloc = arrBytes + 16 * ((long long)m + 1);

    // ---- queries ----
    const int Q = 1000, P = 300, S = 15;
    const char* hit[Q];
    for (int i = 0; i < Q; i++) hit[i] = all[rnd() % m].w;
    static char pre[P][8];
    for (int i = 0; i < P; i++) {
        const char* w = all[rnd() % m].w;
        int len = 2 + rnd() % 2;
        for (int j = 0; j < len; j++) pre[i][j] = w[j];
        pre[i][len] = '\0';
    }
    static char typos[S][MAXLEN + 2];
    for (int i = 0; i < S; i++) {
        strcpy(typos[i], all[rnd() % m].w);
        int pos = rnd() % strlen(typos[i]);
        char c = 'a' + rnd() % 26;
        if (c == typos[i][pos]) c = (c == 'z') ? 'a' : c + 1;
        typos[i][pos] = c;                         // one wrong letter
    }

    // correctness cross-check: all structures must agree
    bool agree = true;
    Match r1[5], r2[5], r3[5];
    for (int i = 0; i < P; i++) {
        int a = radix.complete(pre[i], 5, r1);
        int b = ncomplete(nroot, pre[i], 5, r2);
        int c = acomplete(arr, m, pre[i], 5, r3);
        if (!sameLists(r1, a, r2, b) || !sameLists(r1, a, r3, c)) agree = false;
    }
    for (int i = 0; i < S; i++) {
        int a = radix.suggest(typos[i], 1, 5, r1);
        int c = asuggest(arr, m, typos[i], 1, 5, r3);
        if (!sameLists(r1, a, r3, c)) agree = false;
    }
    for (int i = 0; i < Q; i++)
        if (radix.getFreq(hit[i]) != nget(nroot, hit[i]) || radix.getFreq(hit[i]) != afind(arr, m, hit[i]))
            agree = false;

    // contains
    const int R = 50;
    c0 = clock();
    for (int r = 0; r < R; r++) for (int i = 0; i < Q; i++) sink = sink + radix.getFreq(hit[i]);
    double cRadix = usPer(c0, (long long)R * Q);
    c0 = clock();
    for (int r = 0; r < R; r++) for (int i = 0; i < Q; i++) sink = sink + nget(nroot, hit[i]);
    double cNaive = usPer(c0, (long long)R * Q);
    c0 = clock();
    for (int r = 0; r < R; r++) for (int i = 0; i < Q; i++) sink = sink + afind(arr, m, hit[i]);
    double cArr = usPer(c0, (long long)R * Q);

    // complete (top 5)
    const int R2 = 3;
    Match res[5];
    c0 = clock();
    for (int r = 0; r < R2; r++) for (int i = 0; i < P; i++) sink = sink + radix.complete(pre[i], 5, res);
    double pRadix = usPer(c0, (long long)R2 * P);
    c0 = clock();
    for (int r = 0; r < R2; r++) for (int i = 0; i < P; i++) sink = sink + ncomplete(nroot, pre[i], 5, res);
    double pNaive = usPer(c0, (long long)R2 * P);
    c0 = clock();
    for (int r = 0; r < R2; r++) for (int i = 0; i < P; i++) sink = sink + acomplete(arr, m, pre[i], 5, res);
    double pArr = usPer(c0, (long long)R2 * P);

    // suggest (1 edit): radix trie vs scanning every word
    c0 = clock();
    for (int r = 0; r < 5; r++) for (int i = 0; i < S; i++) sink = sink + radix.suggest(typos[i], 1, 5, res);
    double sRadix = usPer(c0, 5LL * S);
    c0 = clock();
    for (int i = 0; i < S; i++) sink = sink + asuggest(arr, m, typos[i], 1, 5, res);
    double sArr = usPer(c0, S);

    printf("\n=== %d unique words, radix trie has %lld nodes (naive trie %lld) ===\n",
           m, radixNodes, nnodes);
    printf("%-16s %9s %11s %10s %12s %12s %12s\n",
           "structure", "B/word", "B/word+ovh", "build ms", "contains us", "complete us", "suggest us");
    printf("%-16s %9.1f %11.1f %10.1f %12.3f %12.2f %12.1f\n", "radix trie",
           (double)radixBytes / m, (double)radixAlloc / m, buildRadix, cRadix, pRadix, sRadix);
    printf("%-16s %9.1f %11.1f %10.1f %12.3f %12.2f %12s\n", "26-pointer trie",
           (double)naiveBytes / m, (double)naiveAlloc / m, buildNaive, cNaive, pNaive, "-");
    printf("%-16s %9.1f %11.1f %10.1f %12.3f %12.2f %12.1f\n", "sorted char*[]",
           (double)arrBytes / m, (double)arrAlloc / m, buildArr, cArr, pArr, sArr);
    printf("results agree across structures: %s\n", agree ? "yes" : "NO - BUG");

    nfree(nroot);
    delete[] arr;
    delete[] shuf;
    for (int i = 0; i < m; i++) delete[] all[i].w;
    delete[] all;
}

// one lower-case word from the start of a line; false if the line has no valid word
static bool parseWord(const char* line, char* out) {
    int i = 0, w = 0;
    while (line[i] == ' ' || line[i] == '\t') i++;
    while (line[i] != '\0' && line[i] != ' ' && line[i] != '\t' && line[i] != '\r' && w < MAXLEN + 1) {
        char ch = line[i++];
        if (ch >= 'A' && ch <= 'Z') ch = ch - 'A' + 'a';
        out[w++] = ch;
    }
    out[w] = '\0';
    return isValidWord(out);
}

int main(int argc, char** argv) {
    if (argc > 1) {
        char line[256], word[MAXLEN + 2];
        int count = 0;
        {
            ifstream in(argv[1]);
            if (!in) { printf("Cannot open %s\n", argv[1]); return 1; }
            while (in.getline(line, 256)) if (parseWord(line, word)) count++;
        }
        if (count == 0) { printf("No valid words in %s\n", argv[1]); return 1; }
        Entry* all = new Entry[count];
        ifstream in(argv[1]);
        int i = 0;
        while (in.getline(line, 256) && i < count)
            if (parseWord(line, word)) { all[i].w = dupStr(word); all[i].f = 1 + rnd() % 1000; i++; }
        runBench(all, i);
        return 0;
    }

    const int sizes[3] = {1000, 10000, 100000};
    for (int s = 0; s < 3; s++) {
        int n = sizes[s];
        Entry* all = new Entry[n];
        char word[64];
        for (int i = 0; i < n; i++) {
            genWord(word);
            all[i].w = dupStr(word);
            all[i].f = 1 + rnd() % 1000;
        }
        runBench(all, n);
    }
    printf("\nB/word = bytes per word. +ovh adds ~16 bytes per heap allocation (typical malloc).\n"
           "us = microseconds per query (complete = top 5 words; suggest = 1 edit, top 5).\n");
    return 0;
}
