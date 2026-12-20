// tests.cpp - checks every feature and the invariants
// Build: g++ -std=c++11 -O2 -Wall -Wextra tests.cpp trie.cpp -o tests
#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdio>
#include "trie.h"
using namespace std;

static int total = 0, failed = 0;
#define CHECK(condition) do { total++; if (!(condition)) { failed++; \
    cout << "FAIL line " << __LINE__ << ": " << #condition << "\n"; } } while (0)

static bool same(const char* firstWord, const char* secondWord) {
    return strcmp(firstWord, secondWord) == 0;
}

// plain Levenshtein by the textbook table (independent of the trie code)
static int editDist(const char* firstWord, const char* secondWord) {
    int firstWordLength = strlen(firstWord);
    int secondWordLength = strlen(secondWord);
    int distanceTable[MAXLEN + 1][MAXLEN + 1];
    for (int firstPrefixLength = 0; firstPrefixLength <= firstWordLength;
         firstPrefixLength++)
        distanceTable[firstPrefixLength][0] = firstPrefixLength;
    for (int secondPrefixLength = 0; secondPrefixLength <= secondWordLength;
         secondPrefixLength++)
        distanceTable[0][secondPrefixLength] = secondPrefixLength;
    for (int firstPrefixLength = 1; firstPrefixLength <= firstWordLength;
         firstPrefixLength++)
        for (int secondPrefixLength = 1; secondPrefixLength <= secondWordLength;
             secondPrefixLength++) {
            int substitutionCost =
                (firstWord[firstPrefixLength - 1] ==
                 secondWord[secondPrefixLength - 1]) ? 0 : 1;
            int minimumDistance =
                distanceTable[firstPrefixLength - 1][secondPrefixLength - 1] +
                substitutionCost;
            if (distanceTable[firstPrefixLength - 1][secondPrefixLength] + 1 <
                minimumDistance) {
                minimumDistance =
                    distanceTable[firstPrefixLength - 1][secondPrefixLength] + 1;
            }
            if (distanceTable[firstPrefixLength][secondPrefixLength - 1] + 1 <
                minimumDistance) {
                minimumDistance =
                    distanceTable[firstPrefixLength][secondPrefixLength - 1] + 1;
            }
            distanceTable[firstPrefixLength][secondPrefixLength] = minimumDistance;
        }
    return distanceTable[firstWordLength][secondWordLength];
}

static void fillExample(Trie& trie) {
    trie.insert("car", 5);
    trie.insert("cat", 3);
    trie.insert("card", 7);
    trie.insert("care", 4);
    trie.insert("dot", 2);
}

// ---------------------------------------------------------------- fixed tests

static void testInsertAndLookup() {
    Trie trie;
    fillExample(trie);
    CHECK(trie.wordCount() == 5);
    CHECK(trie.nodeCount() == 6);           // ca, r, t, d, e, dot
    CHECK(trie.checkInvariants());

    CHECK(trie.contains("car") && trie.contains("card") && trie.contains("care"));
    CHECK(trie.contains("cat") && trie.contains("dot"));
    CHECK(!trie.contains("ca"));            // branch point, not a word
    CHECK(!trie.contains("cars"));
    CHECK(!trie.contains("do"));            // ends in the middle of an edge
    CHECK(!trie.contains("zebra"));
    CHECK(trie.getFreq("card") == 7);

    CHECK(!trie.insert("Cat", 1));          // capital letter
    CHECK(!trie.insert("", 1));
    CHECK(!trie.insert("a1", 1));
    CHECK(!trie.insert("dog", 0));          // frequency must be >= 1
    CHECK(trie.wordCount() == 5);

    CHECK(trie.insert("ca", 9));             // word that ends on a branch point
    CHECK(trie.contains("ca") && trie.getFreq("ca") == 9);
    CHECK(trie.nodeCount() == 6);
    CHECK(trie.insert("car", 11));           // overwrite frequency
    CHECK(trie.getFreq("car") == 11 && trie.wordCount() == 6);
    CHECK(trie.checkInvariants());

    Trie secondTrie;                         // word that ends in the middle of an edge
    secondTrie.insert("card", 1);
    secondTrie.insert("ca", 2);
    CHECK(secondTrie.contains("card") && secondTrie.contains("ca") &&
          !secondTrie.contains("car"));
    CHECK(secondTrie.nodeCount() == 2 && secondTrie.checkInvariants());
}

static void testComplete() {
    Trie trie;
    fillExample(trie);
    Match matches[10];
    int matchCount;

    matchCount = trie.complete("ca", 3, matches);
    CHECK(matchCount == 3 && same(matches[0].word, "card") &&
          same(matches[1].word, "car") && same(matches[2].word, "care"));
    matchCount = trie.complete("ca", 10, matches);
    CHECK(matchCount == 4 && same(matches[3].word, "cat"));
    matchCount = trie.complete("c", 2, matches);
    CHECK(matchCount == 2 && same(matches[0].word, "card") &&
          same(matches[1].word, "car"));
    matchCount = trie.complete("car", 10, matches);
    CHECK(matchCount == 3 && same(matches[0].word, "card"));
    matchCount = trie.complete("do", 5, matches); // prefix ends inside edge "dot"
    CHECK(matchCount == 1 && same(matches[0].word, "dot"));
    matchCount = trie.complete("d", 5, matches);
    CHECK(matchCount == 1 && same(matches[0].word, "dot"));
    matchCount = trie.complete("dot", 5, matches);
    CHECK(matchCount == 1);
    CHECK(trie.complete("dots", 5, matches) == 0);
    CHECK(trie.complete("x", 5, matches) == 0);
    CHECK(trie.complete("cab", 5, matches) == 0);
    CHECK(trie.complete("ce", 5, matches) == 0); // mismatch inside edge "ca"
    CHECK(trie.complete("ca", 0, matches) == 0);
    matchCount = trie.complete("", 2, matches);   // empty prefix = best words overall
    CHECK(matchCount == 2 && same(matches[0].word, "card") &&
          same(matches[1].word, "car"));
}

static void testSuggest() {
    Trie trie;
    fillExample(trie);
    Match matches[10];
    int matchCount;

    matchCount = trie.suggest("cr", 1, 5, matches);
    CHECK(matchCount == 1 && same(matches[0].word, "car") && matches[0].dist == 1);
    matchCount = trie.suggest("cat", 1, 5, matches); // exact word first, then neighbours
    CHECK(matchCount == 2 && same(matches[0].word, "cat") && matches[0].dist == 0);
    CHECK(same(matches[1].word, "car") && matches[1].dist == 1);
    CHECK(trie.suggest("cta", 1, 5, matches) == 0); // a swap costs 2 in Levenshtein
    matchCount = trie.suggest("cta", 2, 5, matches);
    CHECK(matchCount == 2 && same(matches[0].word, "car") &&
          same(matches[1].word, "cat"));
    CHECK(trie.suggest("zzzzzz", 2, 5, matches) == 0);
    CHECK(trie.suggest("cat", -1, 5, matches) == 0);
    CHECK(trie.suggest("Cat", 1, 5, matches) == 0);
    matchCount = trie.suggest("dt", 1, 5, matches);
    CHECK(matchCount == 1 && same(matches[0].word, "dot"));
    matchCount = trie.suggest("cat", 10, 2, matches); // maxMatches limits result size
    CHECK(matchCount == 2);
}

static void testBump() {
    Trie trie;
    fillExample(trie);
    Match matches[3];
    for (int bumpCount = 0; bumpCount < 5; bumpCount++) CHECK(trie.bump("cat"));
    CHECK(trie.getFreq("cat") == 8);
    CHECK(!trie.bump("xyz"));
    CHECK(!trie.bump("ca"));
    CHECK(trie.complete("ca", 1, matches) == 1 &&
          same(matches[0].word, "cat"));
}

static void testErase() {
    Trie trie;
    fillExample(trie);

    CHECK(trie.erase("card"));              // leaf removed, parent "r" is still a word
    CHECK(!trie.contains("card") && trie.contains("car") && trie.contains("care"));
    CHECK(trie.nodeCount() == 5 && trie.checkInvariants());

    CHECK(!trie.erase("zzz"));
    CHECK(!trie.erase("ca"));               // not a word
    CHECK(!trie.erase("card"));             // already gone

    CHECK(trie.erase("car"));               // "r" becomes non-word with one child
    CHECK(!trie.contains("car") && trie.contains("care") && trie.getFreq("care") == 4);
    CHECK(trie.nodeCount() == 4 && trie.checkInvariants());

    CHECK(trie.erase("cat"));               // "ca" now has one child: merge into "care"
    CHECK(trie.contains("care") && trie.getFreq("care") == 4 && trie.contains("dot"));
    CHECK(trie.nodeCount() == 2 && trie.checkInvariants());

    CHECK(trie.erase("dot"));
    CHECK(trie.erase("care"));
    CHECK(trie.wordCount() == 0 && trie.nodeCount() == 0 && trie.checkInvariants());

    fillExample(trie);                   // trie is reusable after being emptied
    CHECK(trie.wordCount() == 5 && trie.nodeCount() == 6 && trie.checkInvariants());

    Trie branchPointTrie;                // erase a word that sits on a branch point
    branchPointTrie.insert("ca", 1);
    branchPointTrie.insert("car", 2);
    branchPointTrie.insert("cat", 3);
    CHECK(branchPointTrie.erase("ca"));  // stays as a plain branch point (2 children)
    CHECK(branchPointTrie.nodeCount() == 3 && branchPointTrie.contains("car") &&
          branchPointTrie.contains("cat") && !branchPointTrie.contains("ca"));
    CHECK(branchPointTrie.checkInvariants());
}

static void testLimits() {
    Trie trie;
    char longestWord[MAXLEN + 2];
    memset(longestWord, 'a', MAXLEN + 1);
    longestWord[MAXLEN + 1] = '\0';
    CHECK(!trie.insert(longestWord, 1));        // MAXLEN + 1 letters: rejected
    longestWord[MAXLEN] = '\0';
    CHECK(trie.insert(longestWord, 1));         // exactly MAXLEN letters: fine
    CHECK(trie.contains(longestWord));
    Match matches[2];
    CHECK(trie.suggest(longestWord, 1, 2, matches) == 1);
    CHECK(trie.erase(longestWord) && trie.wordCount() == 0);
}

static void testLoadFile() {
    {
        ofstream outputFile("tmp_words.txt");
        outputFile << "apple 5\nBanana\nbad!word 2\nkiwi x\n";
    }
    Trie trie;
    CHECK(trie.loadFile("tmp_words.txt") == 3);   // apple, banana, kiwi
    CHECK(trie.getFreq("apple") == 5 && trie.getFreq("banana") == 1 &&
          trie.getFreq("kiwi") == 1);
    CHECK(trie.loadFile("no_such_file.txt") == -1);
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

static int naiveFind(const char* word) {
    for (int entryIndex = 0; entryIndex < ncnt; entryIndex++)
        if (same(nw[entryIndex], word)) return entryIndex;
    return -1;
}

static void randWord(char* generatedWordBuffer, int maxWordLength, int alphabetSize) {
    int generatedWordLength = 1 + rnd() % maxWordLength;
    for (int letterIndex = 0; letterIndex < generatedWordLength; letterIndex++)
        generatedWordBuffer[letterIndex] = 'a' + rnd() % alphabetSize;
    generatedWordBuffer[generatedWordLength] = '\0';
}

static void sortMatches(Match* matches, int matchCount) {
    for (int matchIndex = 1; matchIndex < matchCount; matchIndex++) {
        Match currentMatch = matches[matchIndex];
        int previousIndex = matchIndex - 1;
        while (previousIndex >= 0 && matchBetter(currentMatch, matches[previousIndex])) {
            matches[previousIndex + 1] = matches[previousIndex];
            previousIndex--;
        }
        matches[previousIndex + 1] = currentMatch;
    }
}

static bool sameLists(const Match* actualMatches, int actualCount, int maxMatches,
                      int expectedCount) {
    int expectedResultCount = expectedCount < maxMatches ? expectedCount : maxMatches;
    if (actualCount != expectedResultCount) return false;
    for (int matchIndex = 0; matchIndex < actualCount; matchIndex++)
        if (!same(actualMatches[matchIndex].word, bm[matchIndex].word) ||
            actualMatches[matchIndex].freq != bm[matchIndex].freq ||
            actualMatches[matchIndex].dist != bm[matchIndex].dist)
            return false;
    return true;
}

static void testRandom() {
    Trie trie;
    const int randomizedStepCount = 8000;
    for (int stepIndex = 0; stepIndex < randomizedStepCount && failed == 0; stepIndex++) {
        char word[16];
        int operation = rnd() % 10;

        if (operation <= 4) {                            // insert
            randWord(word, 7, 4);
            int frequency = 1 + rnd() % 20;
            int dictionaryIndex = naiveFind(word);
            if (dictionaryIndex >= 0) nf[dictionaryIndex] = frequency;
            else {
                strcpy(nw[ncnt], word);
                nf[ncnt] = frequency;
                ncnt++;
            }
            CHECK(trie.insert(word, frequency));
        } else if (operation <= 6) {                     // erase
            if (ncnt > 0 && rnd() % 2) strcpy(word, nw[rnd() % ncnt]);
            else randWord(word, 7, 4);
            int dictionaryIndex = naiveFind(word);
            bool expectedPresent = dictionaryIndex >= 0;
            if (expectedPresent) {
                if (dictionaryIndex != ncnt - 1) {
                    memmove(nw[dictionaryIndex], nw[ncnt - 1],
                            strlen(nw[ncnt - 1]) + 1);
                    nf[dictionaryIndex] = nf[ncnt - 1];
                }
                ncnt--;
            }
            CHECK(trie.erase(word) == expectedPresent);
        } else if (operation == 7) {                     // bump
            if (ncnt > 0 && rnd() % 2) strcpy(word, nw[rnd() % ncnt]);
            else randWord(word, 7, 4);
            int dictionaryIndex = naiveFind(word);
            if (dictionaryIndex >= 0) nf[dictionaryIndex]++;
            CHECK(trie.bump(word) == (dictionaryIndex >= 0));
        } else if (operation == 8) {                     // lookups + complete
            randWord(word, 7, 4);
            int dictionaryIndex = naiveFind(word);
            CHECK(trie.contains(word) == (dictionaryIndex >= 0));
            CHECK(trie.getFreq(word) ==
                  (dictionaryIndex >= 0 ? nf[dictionaryIndex] : 0));

            char prefix[8];
            int prefixLength = rnd() % 4;
            for (int prefixIndex = 0; prefixIndex < prefixLength; prefixIndex++)
                prefix[prefixIndex] = 'a' + rnd() % 4;
            prefix[prefixLength] = '\0';
            int maxMatches = 1 + rnd() % 6;
            int expectedMatchCount = 0;
            for (int entryIndex = 0; entryIndex < ncnt; entryIndex++)
                if (strncmp(nw[entryIndex], prefix, prefixLength) == 0) {
                    strcpy(bm[expectedMatchCount].word, nw[entryIndex]);
                    bm[expectedMatchCount].freq = nf[entryIndex];
                    bm[expectedMatchCount].dist = 0;
                    expectedMatchCount++;
                }
            sortMatches(bm, expectedMatchCount);
            Match actualMatches[8];
            int actualMatchCount = trie.complete(prefix, maxMatches, actualMatches);
            CHECK(sameLists(actualMatches, actualMatchCount, maxMatches,
                            expectedMatchCount));
        } else {                                         // suggest
            randWord(word, 6, 5); // letter 'e' never appears in the dictionary
            int maxEditDistance = rnd() % 3;
            int maxMatches = 1 + rnd() % 8;
            int expectedMatchCount = 0;
            for (int entryIndex = 0; entryIndex < ncnt; entryIndex++) {
                int editDistance = editDist(nw[entryIndex], word);
                if (editDistance <= maxEditDistance) {
                    strcpy(bm[expectedMatchCount].word, nw[entryIndex]);
                    bm[expectedMatchCount].freq = nf[entryIndex];
                    bm[expectedMatchCount].dist = editDistance;
                    expectedMatchCount++;
                }
            }
            sortMatches(bm, expectedMatchCount);
            Match actualMatches[10];
            int actualMatchCount =
                trie.suggest(word, maxEditDistance, maxMatches, actualMatches);
            CHECK(sameLists(actualMatches, actualMatchCount, maxMatches,
                            expectedMatchCount));
        }

        if (operation <= 7) {                            // after every change
            CHECK(trie.checkInvariants());
            CHECK(trie.wordCount() == ncnt);
        }
        if (failed != 0)
            cout << "  (random test stopped at step " << stepIndex << ")\n";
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
