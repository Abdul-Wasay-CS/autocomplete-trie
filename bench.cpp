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

static char* dupStr(const char* sourceString) {
    char* duplicate = new char[strlen(sourceString) + 1];
    strcpy(duplicate, sourceString);
    return duplicate;
}

// pronounceable fake words: 2 to 5 syllables, each consonant + vowel (+ maybe a consonant)
static void genWord(char* outputBuffer) {
    const char* consonants = "bcdfghklmnprstvwz";
    const char* vowels = "aeiou";
    int syllableCount = 2 + rnd() % 4;
    int wordLength = 0;
    for (int syllableIndex = 0; syllableIndex < syllableCount; syllableIndex++) {
        outputBuffer[wordLength++] = consonants[rnd() % 17];
        outputBuffer[wordLength++] = vowels[rnd() % 5];
        if (rnd() % 3 == 0) outputBuffer[wordLength++] = consonants[rnd() % 17];
    }
    outputBuffer[wordLength] = '\0';
}

static void msort(Entry* entries, Entry* temporaryEntries,
                  int startIndex, int endIndex) {
    if (endIndex - startIndex < 2) return;
    int middleIndex = (startIndex + endIndex) / 2;
    msort(entries, temporaryEntries, startIndex, middleIndex);
    msort(entries, temporaryEntries, middleIndex, endIndex);
    int leftIndex = startIndex;
    int rightIndex = middleIndex;
    int mergeIndex = startIndex;
    while (leftIndex < middleIndex && rightIndex < endIndex) {
        if (strcmp(entries[leftIndex].w, entries[rightIndex].w) <= 0)
            temporaryEntries[mergeIndex++] = entries[leftIndex++];
        else
            temporaryEntries[mergeIndex++] = entries[rightIndex++];
    }
    while (leftIndex < middleIndex)
        temporaryEntries[mergeIndex++] = entries[leftIndex++];
    while (rightIndex < endIndex)
        temporaryEntries[mergeIndex++] = entries[rightIndex++];
    for (mergeIndex = startIndex; mergeIndex < endIndex; mergeIndex++)
        entries[mergeIndex] = temporaryEntries[mergeIndex];
}

// Keep the first of each equal run in the sorted entries and free the duplicates.
static int dedupe(Entry* entries, int entryCount) {
    int uniqueEntryCount = 0;
    for (int entryIndex = 0; entryIndex < entryCount; entryIndex++) {
        if (uniqueEntryCount > 0 &&
            strcmp(entries[uniqueEntryCount - 1].w, entries[entryIndex].w) == 0) {
            delete[] entries[entryIndex].w;
        } else {
            entries[uniqueEntryCount++] = entries[entryIndex];
        }
    }
    return uniqueEntryCount;
}

static int editDist(const char* firstWord, const char* secondWord) {
    int firstWordLength = strlen(firstWord);
    int secondWordLength = strlen(secondWord);
    int previousRow[MAXLEN + 2], currentRow[MAXLEN + 2];
    for (int prefixLength = 0; prefixLength <= secondWordLength; prefixLength++)
        previousRow[prefixLength] = prefixLength;
    for (int firstWordPrefixLength = 1; firstWordPrefixLength <= firstWordLength;
         firstWordPrefixLength++) {
        currentRow[0] = firstWordPrefixLength;
        for (int secondWordPrefixLength = 1;
             secondWordPrefixLength <= secondWordLength; secondWordPrefixLength++) {
            int substitutionCost =
                (firstWord[firstWordPrefixLength - 1] ==
                 secondWord[secondWordPrefixLength - 1]) ? 0 : 1;
            int minimumDistance =
                previousRow[secondWordPrefixLength - 1] + substitutionCost;
            if (previousRow[secondWordPrefixLength] + 1 < minimumDistance)
                minimumDistance = previousRow[secondWordPrefixLength] + 1;
            if (currentRow[secondWordPrefixLength - 1] + 1 < minimumDistance)
                minimumDistance = currentRow[secondWordPrefixLength - 1] + 1;
            currentRow[secondWordPrefixLength] = minimumDistance;
        }
        for (int prefixLength = 0; prefixLength <= secondWordLength; prefixLength++)
            previousRow[prefixLength] = currentRow[prefixLength];
    }
    return previousRow[secondWordLength];
}

// ------------------------------------------------------------ naive 26-pointer trie

struct NNode { NNode* kid[26]; int freq; };
static long long nnodes = 0;

static NNode* nnew() {
    NNode* node = new NNode;
    for (int childIndex = 0; childIndex < 26; childIndex++)
        node->kid[childIndex] = nullptr;
    node->freq = 0;
    nnodes++;
    return node;
}
static void ninsert(NNode* rootNode, const char* word, int frequency) {
    NNode* currentNode = rootNode;
    for (; *word; word++) {
        int childIndex = *word - 'a';
        if (currentNode->kid[childIndex] == nullptr)
            currentNode->kid[childIndex] = nnew();
        currentNode = currentNode->kid[childIndex];
    }
    currentNode->freq = frequency;
}
static int nget(const NNode* rootNode, const char* word) {
    const NNode* currentNode = rootNode;
    for (; *word && currentNode != nullptr; word++)
        currentNode = currentNode->kid[*word - 'a'];
    return currentNode != nullptr ? currentNode->freq : 0;
}
static void ncollect(const NNode* node, char* wordBuffer, int wordLength,
                     int maxMatches, Match matches[], int& matchCount) {
    wordBuffer[wordLength] = '\0';
    if (node->freq > 0)
        offerMatch(matches, matchCount, maxMatches, wordBuffer, node->freq, 0);
    for (int childIndex = 0; childIndex < 26; childIndex++)
        if (node->kid[childIndex] != nullptr) {
            wordBuffer[wordLength] = 'a' + childIndex;
            ncollect(node->kid[childIndex], wordBuffer, wordLength + 1,
                     maxMatches, matches, matchCount);
        }
}
static int ncomplete(const NNode* rootNode, const char* prefix,
                     int maxMatches, Match matches[]) {
    char wordBuffer[MAXLEN + 2];
    const NNode* currentNode = rootNode;
    int prefixLength = strlen(prefix);
    for (int prefixIndex = 0; prefixIndex < prefixLength; prefixIndex++) {
        currentNode = currentNode->kid[prefix[prefixIndex] - 'a'];
        if (currentNode == nullptr) return 0;
        wordBuffer[prefixIndex] = prefix[prefixIndex];
    }
    int matchCount = 0;
    ncollect(currentNode, wordBuffer, prefixLength, maxMatches, matches, matchCount);
    return matchCount;
}
static void nfree(NNode* node) {
    for (int childIndex = 0; childIndex < 26; childIndex++)
        if (node->kid[childIndex] != nullptr) nfree(node->kid[childIndex]);
    delete node;
}

// ------------------------------------------------------------ sorted array baseline

static int lowerBound(const Entry* entries, int entryCount, const char* key) {
    int lowerIndex = 0;
    int upperIndex = entryCount;
    while (lowerIndex < upperIndex) {
        int middleIndex = (lowerIndex + upperIndex) / 2;
        if (strcmp(entries[middleIndex].w, key) < 0)
            lowerIndex = middleIndex + 1;
        else
            upperIndex = middleIndex;
    }
    return lowerIndex;
}
static int afind(const Entry* entries, int entryCount, const char* key) {
    int entryIndex = lowerBound(entries, entryCount, key);
    return (entryIndex < entryCount &&
            strcmp(entries[entryIndex].w, key) == 0) ? entries[entryIndex].f : 0;
}
static int acomplete(const Entry* entries, int entryCount, const char* prefix,
                     int maxMatches, Match matches[]) {
    int prefixLength = strlen(prefix);
    int matchCount = 0;
    for (int entryIndex = lowerBound(entries, entryCount, prefix);
         entryIndex < entryCount &&
         strncmp(entries[entryIndex].w, prefix, prefixLength) == 0; entryIndex++) {
        offerMatch(matches, matchCount, maxMatches, entries[entryIndex].w,
                   entries[entryIndex].f, 0);
    }
    return matchCount;
}
static int asuggest(const Entry* entries, int entryCount, const char* inputWord,
                    int maxEditDistance, int maxMatches, Match matches[]) {
    int matchCount = 0;
    for (int entryIndex = 0; entryIndex < entryCount; entryIndex++) {
        int editDistance = editDist(entries[entryIndex].w, inputWord);
        if (editDistance <= maxEditDistance) {
            offerMatch(matches, matchCount, maxMatches, entries[entryIndex].w,
                       entries[entryIndex].f, editDistance);
        }
    }
    return matchCount;
}

// ------------------------------------------------------------ timing helpers

static double msSince(clock_t startTime) {
    return (double)(clock() - startTime) * 1000.0 / CLOCKS_PER_SEC;
}
static double usPer(clock_t startTime, long long operationCount) {
    return (double)(clock() - startTime) * 1e6 / CLOCKS_PER_SEC /
           (double)operationCount;
}

static bool sameLists(const Match* firstMatches, int firstMatchCount,
                      const Match* secondMatches, int secondMatchCount) {
    if (firstMatchCount != secondMatchCount) return false;
    for (int matchIndex = 0; matchIndex < firstMatchCount; matchIndex++)
        if (strcmp(firstMatches[matchIndex].word, secondMatches[matchIndex].word) != 0 ||
            firstMatches[matchIndex].freq != secondMatches[matchIndex].freq ||
            firstMatches[matchIndex].dist != secondMatches[matchIndex].dist)
            return false;
    return true;
}

static volatile long long sink = 0;     // stops the compiler from deleting the loops

// entries[0..entryCount) are raw words (maybe duplicates). Takes ownership of everything.
static void runBench(Entry* entries, int entryCount) {
    Entry* temporaryEntries = new Entry[entryCount];
    msort(entries, temporaryEntries, 0, entryCount);
    int uniqueEntryCount = dedupe(entries, entryCount);
    delete[] temporaryEntries;

    Entry* shuffledEntries = new Entry[uniqueEntryCount];
    for (int entryIndex = 0; entryIndex < uniqueEntryCount; entryIndex++)
        shuffledEntries[entryIndex] = entries[entryIndex];
    for (int entryIndex = uniqueEntryCount - 1; entryIndex > 0; entryIndex--) {
        int swapIndex = rnd() % (entryIndex + 1);
        Entry temporaryEntry = shuffledEntries[entryIndex];
        shuffledEntries[entryIndex] = shuffledEntries[swapIndex];
        shuffledEntries[swapIndex] = temporaryEntry;
    }

    Trie radixTrie;
    clock_t phaseStartTime = clock();
    for (int entryIndex = 0; entryIndex < uniqueEntryCount; entryIndex++)
        radixTrie.insert(shuffledEntries[entryIndex].w, shuffledEntries[entryIndex].f);
    double radixBuildMilliseconds = msSince(phaseStartTime);

    NNode* naiveTrieRoot = nnew();
    nnodes = 1;
    phaseStartTime = clock();
    for (int entryIndex = 0; entryIndex < uniqueEntryCount; entryIndex++)
        ninsert(naiveTrieRoot, shuffledEntries[entryIndex].w,
                shuffledEntries[entryIndex].f);
    double naiveBuildMilliseconds = msSince(phaseStartTime);

    Entry* sortedEntries = new Entry[uniqueEntryCount];
    Entry* sortBuffer = new Entry[uniqueEntryCount];
    for (int entryIndex = 0; entryIndex < uniqueEntryCount; entryIndex++)
        sortedEntries[entryIndex] = shuffledEntries[entryIndex];
    phaseStartTime = clock();
    msort(sortedEntries, sortBuffer, 0, uniqueEntryCount);
    double sortedArrayBuildMilliseconds = msSince(phaseStartTime);
    delete[] sortBuffer;

    long long radixNodeCount = radixTrie.nodeCount() + 1;
    long long radixMemoryBytes = radixTrie.memoryBytes();
    long long radixMemoryWithOverhead =
        radixMemoryBytes + 16 * 2 * radixNodeCount;
    long long naiveMemoryBytes = nnodes * (long long)sizeof(NNode);
    long long naiveMemoryWithOverhead = naiveMemoryBytes + 16 * nnodes;
    long long sortedArrayMemoryBytes =
        (long long)uniqueEntryCount * sizeof(Entry);
    for (int entryIndex = 0; entryIndex < uniqueEntryCount; entryIndex++)
        sortedArrayMemoryBytes += strlen(sortedEntries[entryIndex].w) + 1;
    long long sortedArrayMemoryWithOverhead =
        sortedArrayMemoryBytes + 16 * ((long long)uniqueEntryCount + 1);

    const int lookupQueryCount = 1000;
    const int prefixQueryCount = 300;
    const int typoQueryCount = 15;
    const char* lookupWords[lookupQueryCount];
    for (int queryIndex = 0; queryIndex < lookupQueryCount; queryIndex++)
        lookupWords[queryIndex] = entries[rnd() % uniqueEntryCount].w;
    static char prefixQueries[prefixQueryCount][8];
    for (int queryIndex = 0; queryIndex < prefixQueryCount; queryIndex++) {
        const char* sourceWord = entries[rnd() % uniqueEntryCount].w;
        int prefixLength = 2 + rnd() % 2;
        for (int prefixIndex = 0; prefixIndex < prefixLength; prefixIndex++)
            prefixQueries[queryIndex][prefixIndex] = sourceWord[prefixIndex];
        prefixQueries[queryIndex][prefixLength] = '\0';
    }
    static char typoQueries[typoQueryCount][MAXLEN + 2];
    for (int queryIndex = 0; queryIndex < typoQueryCount; queryIndex++) {
        strcpy(typoQueries[queryIndex], entries[rnd() % uniqueEntryCount].w);
        int typoCharacterIndex = rnd() % strlen(typoQueries[queryIndex]);
        char replacementLetter = 'a' + rnd() % 26;
        if (replacementLetter == typoQueries[queryIndex][typoCharacterIndex]) {
            replacementLetter = (replacementLetter == 'z') ? 'a' : replacementLetter + 1;
        }
        typoQueries[queryIndex][typoCharacterIndex] = replacementLetter;
    }

    bool resultsAgree = true;
    Match radixMatches[5], naiveMatches[5], sortedArrayMatches[5];
    for (int queryIndex = 0; queryIndex < prefixQueryCount; queryIndex++) {
        int radixMatchCount =
            radixTrie.complete(prefixQueries[queryIndex], 5, radixMatches);
        int naiveMatchCount =
            ncomplete(naiveTrieRoot, prefixQueries[queryIndex], 5, naiveMatches);
        int sortedArrayMatchCount =
            acomplete(sortedEntries, uniqueEntryCount, prefixQueries[queryIndex],
                      5, sortedArrayMatches);
        if (!sameLists(radixMatches, radixMatchCount, naiveMatches, naiveMatchCount) ||
            !sameLists(radixMatches, radixMatchCount, sortedArrayMatches,
                       sortedArrayMatchCount)) {
            resultsAgree = false;
        }
    }
    for (int queryIndex = 0; queryIndex < typoQueryCount; queryIndex++) {
        int radixMatchCount =
            radixTrie.suggest(typoQueries[queryIndex], 1, 5, radixMatches);
        int sortedArrayMatchCount =
            asuggest(sortedEntries, uniqueEntryCount, typoQueries[queryIndex], 1,
                     5, sortedArrayMatches);
        if (!sameLists(radixMatches, radixMatchCount, sortedArrayMatches,
                       sortedArrayMatchCount)) {
            resultsAgree = false;
        }
    }
    for (int queryIndex = 0; queryIndex < lookupQueryCount; queryIndex++) {
        if (radixTrie.getFreq(lookupWords[queryIndex]) !=
                nget(naiveTrieRoot, lookupWords[queryIndex]) ||
            radixTrie.getFreq(lookupWords[queryIndex]) !=
                afind(sortedEntries, uniqueEntryCount, lookupWords[queryIndex])) {
            resultsAgree = false;
        }
    }

    const int lookupRepetitionCount = 50;
    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < lookupRepetitionCount;
         repetitionIndex++)
        for (int queryIndex = 0; queryIndex < lookupQueryCount; queryIndex++)
            sink = sink + radixTrie.getFreq(lookupWords[queryIndex]);
    double radixLookupMicroseconds =
        usPer(phaseStartTime, (long long)lookupRepetitionCount * lookupQueryCount);
    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < lookupRepetitionCount;
         repetitionIndex++)
        for (int queryIndex = 0; queryIndex < lookupQueryCount; queryIndex++)
            sink = sink + nget(naiveTrieRoot, lookupWords[queryIndex]);
    double naiveLookupMicroseconds =
        usPer(phaseStartTime, (long long)lookupRepetitionCount * lookupQueryCount);
    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < lookupRepetitionCount;
         repetitionIndex++)
        for (int queryIndex = 0; queryIndex < lookupQueryCount; queryIndex++)
            sink = sink + afind(sortedEntries, uniqueEntryCount,
                                lookupWords[queryIndex]);
    double sortedArrayLookupMicroseconds =
        usPer(phaseStartTime, (long long)lookupRepetitionCount * lookupQueryCount);

    const int completionRepetitionCount = 3;
    Match resultMatches[5];
    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < completionRepetitionCount;
         repetitionIndex++)
        for (int queryIndex = 0; queryIndex < prefixQueryCount; queryIndex++)
            sink = sink + radixTrie.complete(prefixQueries[queryIndex], 5, resultMatches);
    double radixCompletionMicroseconds =
        usPer(phaseStartTime, (long long)completionRepetitionCount * prefixQueryCount);
    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < completionRepetitionCount;
         repetitionIndex++)
        for (int queryIndex = 0; queryIndex < prefixQueryCount; queryIndex++)
            sink = sink + ncomplete(naiveTrieRoot, prefixQueries[queryIndex],
                                    5, resultMatches);
    double naiveCompletionMicroseconds =
        usPer(phaseStartTime, (long long)completionRepetitionCount * prefixQueryCount);
    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < completionRepetitionCount;
         repetitionIndex++)
        for (int queryIndex = 0; queryIndex < prefixQueryCount; queryIndex++)
            sink = sink + acomplete(sortedEntries, uniqueEntryCount,
                                    prefixQueries[queryIndex], 5, resultMatches);
    double sortedArrayCompletionMicroseconds =
        usPer(phaseStartTime, (long long)completionRepetitionCount * prefixQueryCount);

    phaseStartTime = clock();
    for (int repetitionIndex = 0; repetitionIndex < 5; repetitionIndex++)
        for (int queryIndex = 0; queryIndex < typoQueryCount; queryIndex++)
            sink = sink + radixTrie.suggest(typoQueries[queryIndex], 1, 5, resultMatches);
    double radixSuggestionMicroseconds = usPer(phaseStartTime, 5LL * typoQueryCount);
    phaseStartTime = clock();
    for (int queryIndex = 0; queryIndex < typoQueryCount; queryIndex++)
        sink = sink + asuggest(sortedEntries, uniqueEntryCount,
                               typoQueries[queryIndex], 1, 5, resultMatches);
    double sortedArraySuggestionMicroseconds =
        usPer(phaseStartTime, typoQueryCount);

    printf("\n=== %d unique words, radix trie has %lld nodes (naive trie %lld) ===\n",
           uniqueEntryCount, radixNodeCount, nnodes);
    printf("%-16s %9s %11s %10s %12s %12s %12s\n",
           "structure", "B/word", "B/word+ovh", "build ms", "contains us",
           "complete us", "suggest us");
    printf("%-16s %9.1f %11.1f %10.1f %12.3f %12.2f %12.1f\n", "radix trie",
           (double)radixMemoryBytes / uniqueEntryCount,
           (double)radixMemoryWithOverhead / uniqueEntryCount,
           radixBuildMilliseconds, radixLookupMicroseconds,
           radixCompletionMicroseconds, radixSuggestionMicroseconds);
    printf("%-16s %9.1f %11.1f %10.1f %12.3f %12.2f %12s\n", "26-pointer trie",
           (double)naiveMemoryBytes / uniqueEntryCount,
           (double)naiveMemoryWithOverhead / uniqueEntryCount,
           naiveBuildMilliseconds, naiveLookupMicroseconds,
           naiveCompletionMicroseconds, "-");
    printf("%-16s %9.1f %11.1f %10.1f %12.3f %12.2f %12.1f\n", "sorted char*[]",
           (double)sortedArrayMemoryBytes / uniqueEntryCount,
           (double)sortedArrayMemoryWithOverhead / uniqueEntryCount,
           sortedArrayBuildMilliseconds, sortedArrayLookupMicroseconds,
           sortedArrayCompletionMicroseconds, sortedArraySuggestionMicroseconds);
    printf("results agree across structures: %s\n", resultsAgree ? "yes" : "NO - BUG");

    nfree(naiveTrieRoot);
    delete[] sortedEntries;
    delete[] shuffledEntries;
    for (int entryIndex = 0; entryIndex < uniqueEntryCount; entryIndex++)
        delete[] entries[entryIndex].w;
    delete[] entries;
}

// one lower-case word from the start of a line; false if the line has no valid word
static bool parseWord(const char* line, char* wordBuffer) {
    int lineIndex = 0;
    int wordLength = 0;
    while (line[lineIndex] == ' ' || line[lineIndex] == '\t') lineIndex++;
    while (line[lineIndex] != '\0' && line[lineIndex] != ' ' &&
           line[lineIndex] != '\t' && line[lineIndex] != '\r' &&
           wordLength < MAXLEN + 1) {
        char character = line[lineIndex++];
        if (character >= 'A' && character <= 'Z')
            character = character - 'A' + 'a';
        wordBuffer[wordLength++] = character;
    }
    wordBuffer[wordLength] = '\0';
    return isValidWord(wordBuffer);
}

int main(int argumentCount, char** arguments) {
    if (argumentCount > 1) {
        char lineBuffer[256], parsedWord[MAXLEN + 2];
        int validWordCount = 0;
        {
            ifstream inputFile(arguments[1]);
            if (!inputFile) {
                printf("Cannot open %s\n", arguments[1]);
                return 1;
            }
            while (inputFile.getline(lineBuffer, 256))
                if (parseWord(lineBuffer, parsedWord)) validWordCount++;
        }
        if (validWordCount == 0) {
            printf("No valid words in %s\n", arguments[1]);
            return 1;
        }
        Entry* entries = new Entry[validWordCount];
        ifstream inputFile(arguments[1]);
        int entryIndex = 0;
        while (inputFile.getline(lineBuffer, 256) && entryIndex < validWordCount) {
            if (parseWord(lineBuffer, parsedWord)) {
                entries[entryIndex].w = dupStr(parsedWord);
                entries[entryIndex].f = 1 + rnd() % 1000;
                entryIndex++;
            }
        }
        runBench(entries, entryIndex);
        return 0;
    }

    const int datasetSizes[3] = {1000, 10000, 100000};
    for (int sizeIndex = 0; sizeIndex < 3; sizeIndex++) {
        int generatedEntryCount = datasetSizes[sizeIndex];
        Entry* entries = new Entry[generatedEntryCount];
        char generatedWord[64];
        for (int entryIndex = 0; entryIndex < generatedEntryCount; entryIndex++) {
            genWord(generatedWord);
            entries[entryIndex].w = dupStr(generatedWord);
            entries[entryIndex].f = 1 + rnd() % 1000;
        }
        runBench(entries, generatedEntryCount);
    }
    printf("\nB/word = bytes per word. +ovh adds ~16 bytes per heap allocation (typical malloc).\n"
           "us = microseconds per query (complete = top 5 words; suggest = 1 edit, top 5).\n");
    return 0;
}
