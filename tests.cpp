// tests.cpp - checks every feature and the invariants
// Build: g++ -std=c++11 -O2 -Wall -Wextra tests.cpp trie.cpp -o tests
#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdio>
#include "trie.h"
using namespace std;

static int total = 0, failed = 0;
#define CHECK(c) do { total++; if (!(c)) { failed++; \
    cout << "FAIL line " << __LINE__ << ": " << #c << "\n"; } } while (0)

static bool same(const char* a, const char* b) { return strcmp(a, b) == 0; }

// plain Levenshtein by the textbook table (independent of the trie code)
static int editDist(const char* a, const char* b) {
    int la = strlen(a), lb = strlen(b);
    int d[MAXLEN + 1][MAXLEN + 1];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++)
        for (int j = 1; j <= lb; j++) {
            int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            int best = d[i - 1][j - 1] + cost;
            if (d[i - 1][j] + 1 < best) best = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < best) best = d[i][j - 1] + 1;
            d[i][j] = best;
        }
    return d[la][lb];
}

static void fillExample(Trie& t) {
    t.insert("car", 5);
    t.insert("cat", 3);
    t.insert("card", 7);
    t.insert("care", 4);
    t.insert("dot", 2);
}

// ---------------------------------------------------------------- fixed tests

static void testInsertAndLookup() {
    Trie t;
    fillExample(t);
    CHECK(t.wordCount() == 5);
    CHECK(t.nodeCount() == 6);           // ca, r, t, d, e, dot
    CHECK(t.checkInvariants());

    CHECK(t.contains("car") && t.contains("card") && t.contains("care"));
    CHECK(t.contains("cat") && t.contains("dot"));
    CHECK(!t.contains("ca"));            // branch point, not a word
    CHECK(!t.contains("cars"));
    CHECK(!t.contains("do"));            // ends in the middle of an edge
    CHECK(!t.contains("zebra"));
    CHECK(t.getFreq("card") == 7);

    CHECK(!t.insert("Cat", 1));          // capital letter
    CHECK(!t.insert("", 1));
    CHECK(!t.insert("a1", 1));
    CHECK(!t.insert("dog", 0));          // freq must be >= 1
    CHECK(t.wordCount() == 5);

    CHECK(t.insert("ca", 9));            // word that ends on a branch point
    CHECK(t.contains("ca") && t.getFreq("ca") == 9);
    CHECK(t.nodeCount() == 6);
    CHECK(t.insert("car", 11));          // overwrite frequency
    CHECK(t.getFreq("car") == 11 && t.wordCount() == 6);
    CHECK(t.checkInvariants());

    Trie u;                              // word that ends in the middle of an edge
    u.insert("card", 1);
    u.insert("ca", 2);
    CHECK(u.contains("card") && u.contains("ca") && !u.contains("car"));
    CHECK(u.nodeCount() == 2 && u.checkInvariants());
}

static void testComplete() {
    Trie t;
    fillExample(t);
    Match m[10];
    int n;

    n = t.complete("ca", 3, m);
    CHECK(n == 3 && same(m[0].word, "card") && same(m[1].word, "car") && same(m[2].word, "care"));
    n = t.complete("ca", 10, m);
    CHECK(n == 4 && same(m[3].word, "cat"));
    n = t.complete("c", 2, m);
    CHECK(n == 2 && same(m[0].word, "card") && same(m[1].word, "car"));
    n = t.complete("car", 10, m);
    CHECK(n == 3 && same(m[0].word, "card"));
    n = t.complete("do", 5, m);          // prefix ends in the middle of the edge "dot"
    CHECK(n == 1 && same(m[0].word, "dot"));
    n = t.complete("d", 5, m);
    CHECK(n == 1 && same(m[0].word, "dot"));
    n = t.complete("dot", 5, m);
    CHECK(n == 1);
    CHECK(t.complete("dots", 5, m) == 0);
    CHECK(t.complete("x", 5, m) == 0);
    CHECK(t.complete("cab", 5, m) == 0);
    CHECK(t.complete("ce", 5, m) == 0);  // mismatch inside the edge "ca"
    CHECK(t.complete("ca", 0, m) == 0);
    n = t.complete("", 2, m);            // empty prefix = best words overall
    CHECK(n == 2 && same(m[0].word, "card") && same(m[1].word, "car"));
}

static void testSuggest() {
    Trie t;
    fillExample(t);
    Match m[10];
    int n;

    n = t.suggest("cr", 1, 5, m);
    CHECK(n == 1 && same(m[0].word, "car") && m[0].dist == 1);
    n = t.suggest("cat", 1, 5, m);       // exact word first, then neighbours
    CHECK(n == 2 && same(m[0].word, "cat") && m[0].dist == 0);
    CHECK(same(m[1].word, "car") && m[1].dist == 1);
    CHECK(t.suggest("cta", 1, 5, m) == 0);   // a swap costs 2 in plain Levenshtein
    n = t.suggest("cta", 2, 5, m);
    CHECK(n == 2 && same(m[0].word, "car") && same(m[1].word, "cat"));
    CHECK(t.suggest("zzzzzz", 2, 5, m) == 0);
    CHECK(t.suggest("cat", -1, 5, m) == 0);
    CHECK(t.suggest("Cat", 1, 5, m) == 0);
    n = t.suggest("dt", 1, 5, m);
    CHECK(n == 1 && same(m[0].word, "dot"));
    n = t.suggest("cat", 10, 2, m);      // k limits the result size
    CHECK(n == 2);
}

static void testBump() {
    Trie t;
    fillExample(t);
    Match m[3];
    for (int i = 0; i < 5; i++) CHECK(t.bump("cat"));
    CHECK(t.getFreq("cat") == 8);
    CHECK(!t.bump("xyz"));
    CHECK(!t.bump("ca"));
    CHECK(t.complete("ca", 1, m) == 1 && same(m[0].word, "cat"));
}

static void testErase() {
    Trie t;
    fillExample(t);

    CHECK(t.erase("card"));              // leaf removed, parent "r" is still a word
    CHECK(!t.contains("card") && t.contains("car") && t.contains("care"));
    CHECK(t.nodeCount() == 5 && t.checkInvariants());

    CHECK(!t.erase("zzz"));
    CHECK(!t.erase("ca"));               // not a word
    CHECK(!t.erase("card"));             // already gone

    CHECK(t.erase("car"));               // "r" becomes non-word with one child: merge into "re"
    CHECK(!t.contains("car") && t.contains("care") && t.getFreq("care") == 4);
    CHECK(t.nodeCount() == 4 && t.checkInvariants());

    CHECK(t.erase("cat"));               // "ca" now has one child: merge into "care"
    CHECK(t.contains("care") && t.getFreq("care") == 4 && t.contains("dot"));
    CHECK(t.nodeCount() == 2 && t.checkInvariants());

    CHECK(t.erase("dot"));
    CHECK(t.erase("care"));
    CHECK(t.wordCount() == 0 && t.nodeCount() == 0 && t.checkInvariants());

    fillExample(t);                      // trie is reusable after being emptied
    CHECK(t.wordCount() == 5 && t.nodeCount() == 6 && t.checkInvariants());

    Trie u;                              // erase a word that sits on a branch point
    u.insert("ca", 1);
    u.insert("car", 2);
    u.insert("cat", 3);
    CHECK(u.erase("ca"));                // stays as a plain branch point (2 children)
    CHECK(u.nodeCount() == 3 && u.contains("car") && u.contains("cat") && !u.contains("ca"));
    CHECK(u.checkInvariants());
}

static void testLimits() {
    Trie t;
    char longest[MAXLEN + 2];
    memset(longest, 'a', MAXLEN + 1);
    longest[MAXLEN + 1] = '\0';
    CHECK(!t.insert(longest, 1));        // MAXLEN + 1 letters: rejected
    longest[MAXLEN] = '\0';
    CHECK(t.insert(longest, 1));         // exactly MAXLEN letters: fine
    CHECK(t.contains(longest));
    Match m[2];
    CHECK(t.suggest(longest, 1, 2, m) == 1);
    CHECK(t.erase(longest) && t.wordCount() == 0);
}

static void testLoadFile() {
    {
        ofstream out("tmp_words.txt");
        out << "apple 5\nBanana\nbad!word 2\nkiwi x\n";
    }
    Trie t;
    CHECK(t.loadFile("tmp_words.txt") == 3);   // apple, banana, kiwi
    CHECK(t.getFreq("apple") == 5 && t.getFreq("banana") == 1 && t.getFreq("kiwi") == 1);
    CHECK(t.loadFile("no_such_file.txt") == -1);
    remove("tmp_words.txt");
}

// ------------------------------------------------- randomized test vs brute force

static unsigned int seed = 12345;
static unsigned int rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }

const int CAP = 25000;
static char nw[CAP][MAXLEN + 1];     // the "naive" dictionary: plain arrays
static int  nf[CAP];
static int  ncnt = 0;
static Match bm[CAP];

static int naiveFind(const char* w) {
    for (int i = 0; i < ncnt; i++)
        if (same(nw[i], w)) return i;
    return -1;
}

static void randWord(char* out, int maxLen, int letters) {
    int len = 1 + rnd() % maxLen;
    for (int i = 0; i < len; i++) out[i] = 'a' + rnd() % letters;
    out[len] = '\0';
}

static void sortMatches(Match* a, int n) {
    for (int i = 1; i < n; i++) {
        Match key = a[i];
        int j = i - 1;
        while (j >= 0 && matchBetter(key, a[j])) { a[j + 1] = a[j]; j--; }
        a[j + 1] = key;
    }
}

static bool sameLists(const Match* got, int ng, int k, int nb) {
    int expect = nb < k ? nb : k;
    if (ng != expect) return false;
    for (int i = 0; i < ng; i++)
        if (!same(got[i].word, bm[i].word) || got[i].freq != bm[i].freq || got[i].dist != bm[i].dist)
            return false;
    return true;
}

static void testRandom() {
    Trie t;
    int steps = 8000;
    for (int step = 0; step < steps && failed == 0; step++) {
        char w[16];
        int op = rnd() % 10;

        if (op <= 4) {                                   // insert
            randWord(w, 7, 4);
            int f = 1 + rnd() % 20;
            int idx = naiveFind(w);
            if (idx >= 0) nf[idx] = f;
            else { strcpy(nw[ncnt], w); nf[ncnt] = f; ncnt++; }
            CHECK(t.insert(w, f));
        } else if (op <= 6) {                            // erase
            if (ncnt > 0 && rnd() % 2) strcpy(w, nw[rnd() % ncnt]);
            else randWord(w, 7, 4);
            int idx = naiveFind(w);
            bool expect = idx >= 0;
            if (expect) {
                if (idx != ncnt - 1) {
                    memmove(nw[idx], nw[ncnt - 1], strlen(nw[ncnt - 1]) + 1);
                    nf[idx] = nf[ncnt - 1];
                }
                ncnt--;
            }
            CHECK(t.erase(w) == expect);
        } else if (op == 7) {                            // bump
            if (ncnt > 0 && rnd() % 2) strcpy(w, nw[rnd() % ncnt]);
            else randWord(w, 7, 4);
            int idx = naiveFind(w);
            if (idx >= 0) nf[idx]++;
            CHECK(t.bump(w) == (idx >= 0));
        } else if (op == 8) {                            // lookups + complete
            randWord(w, 7, 4);
            int idx = naiveFind(w);
            CHECK(t.contains(w) == (idx >= 0));
            CHECK(t.getFreq(w) == (idx >= 0 ? nf[idx] : 0));

            char prefix[8];
            int plen = rnd() % 4;
            for (int i = 0; i < plen; i++) prefix[i] = 'a' + rnd() % 4;
            prefix[plen] = '\0';
            int k = 1 + rnd() % 6;
            int nb = 0;
            for (int i = 0; i < ncnt; i++)
                if (strncmp(nw[i], prefix, plen) == 0) {
                    strcpy(bm[nb].word, nw[i]); bm[nb].freq = nf[i]; bm[nb].dist = 0; nb++;
                }
            sortMatches(bm, nb);
            Match got[8];
            int ng = t.complete(prefix, k, got);
            CHECK(sameLists(got, ng, k, nb));
        } else {                                         // suggest
            randWord(w, 6, 5);                           // letter 'e' never appears in the dictionary
            int maxEdits = rnd() % 3;
            int k = 1 + rnd() % 8;
            int nb = 0;
            for (int i = 0; i < ncnt; i++) {
                int d = editDist(nw[i], w);
                if (d <= maxEdits) {
                    strcpy(bm[nb].word, nw[i]); bm[nb].freq = nf[i]; bm[nb].dist = d; nb++;
                }
            }
            sortMatches(bm, nb);
            Match got[10];
            int ng = t.suggest(w, maxEdits, k, got);
            CHECK(sameLists(got, ng, k, nb));
        }

        if (op <= 7) {                                   // after every change
            CHECK(t.checkInvariants());
            CHECK(t.wordCount() == ncnt);
        }
        if (failed != 0) cout << "  (random test stopped at step " << step << ")\n";
    }
}

int main() {
    testInsertAndLookup();
    testComplete();
    testSuggest();
    testBump();
    testErase();
    testLimits();
    testLoadFile();
    testRandom();

    cout << (total - failed) << " / " << total << " checks passed\n";
    return failed == 0 ? 0 : 1;
}
