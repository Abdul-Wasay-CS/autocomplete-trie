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

bool isValidWord(const char* word) {
    int wordLength = strlen(word);
    if (wordLength < 1 || wordLength > MAXLEN) return false;
    for (int letterIndex = 0; letterIndex < wordLength; letterIndex++)
        if (word[letterIndex] < 'a' || word[letterIndex] > 'z') return false;
    return true;
}

// smaller distance wins, then higher frequency, then alphabetical order
bool matchBetter(const Match& firstMatch, const Match& secondMatch) {
    if (firstMatch.dist != secondMatch.dist) return firstMatch.dist < secondMatch.dist;
    if (firstMatch.freq != secondMatch.freq) return firstMatch.freq > secondMatch.freq;
    return strcmp(firstMatch.word, secondMatch.word) < 0;
}

// Insert a candidate, retaining at most maxMatches in best-first order.
void offerMatch(Match matches[], int& matchCount, int maxMatches,
                const char* candidateWord, int frequency, int editDistance) {
    // quick reject: list is full and this candidate is clearly worse than the last one
    if (matchCount == maxMatches) {
        const Match& lastMatch = matches[matchCount - 1];
        if (editDistance > lastMatch.dist ||
            (editDistance == lastMatch.dist && frequency < lastMatch.freq)) return;
    }
    Match candidateMatch;
    strcpy(candidateMatch.word, candidateWord);
    candidateMatch.freq = frequency;
    candidateMatch.dist = editDistance;

    int insertionIndex;
    if (matchCount < maxMatches) {
        insertionIndex = matchCount;
        matchCount++;
    } else if (matchBetter(candidateMatch, matches[matchCount - 1])) {
        insertionIndex = matchCount - 1;  // replace the worst one
    } else {
        return;
    }
    matches[insertionIndex] = candidateMatch;
    while (insertionIndex > 0 &&
           matchBetter(matches[insertionIndex], matches[insertionIndex - 1])) {
        Match displacedMatch = matches[insertionIndex];
        matches[insertionIndex] = matches[insertionIndex - 1];
        matches[insertionIndex - 1] = displacedMatch;
        insertionIndex--;
    }
}

// ======================================================================
// Node helpers
// ======================================================================

// Build one node holding a copy of the first labelLength characters of labelText.
static Node* makeNode(const char* labelText, int labelLength, int frequency) {
    Node* node = new Node;
    node->label = new char[labelLength + 1];
    for (int letterIndex = 0; letterIndex < labelLength; letterIndex++)
        node->label[letterIndex] = labelText[letterIndex];
    node->label[labelLength] = '\0';
    node->labelLen = labelLength;
    node->freq = frequency;
    node->firstChild = nullptr;
    node->nextSibling = nullptr;
    return node;
}

// How many letters at the start of label match the start of word?
static int commonLen(const char* edgeLabel, int edgeLabelLength, const char* wordSuffix) {
    int commonLength = 0;
    while (commonLength < edgeLabelLength && wordSuffix[commonLength] != '\0' &&
           edgeLabel[commonLength] == wordSuffix[commonLength]) commonLength++;
    return commonLength;
}

static void freeSubtree(Node* node) {
    Node* childNode = node->firstChild;
    while (childNode != nullptr) {
        Node* nextSibling = childNode->nextSibling;
        freeSubtree(childNode);
        childNode = nextSibling;
    }
    delete[] node->label;
    delete node;
}

// Split an edge after splitLength letters, placing its suffix in a child node.
static void splitEdge(Node* node, int splitLength) {
    Node* suffixNode = makeNode(node->label + splitLength,
                                node->labelLen - splitLength, node->freq);
    suffixNode->firstChild = node->firstChild;

    char* prefixLabel = new char[splitLength + 1];
    for (int letterIndex = 0; letterIndex < splitLength; letterIndex++)
        prefixLabel[letterIndex] = node->label[letterIndex];
    prefixLabel[splitLength] = '\0';
    delete[] node->label;
    node->label = prefixLabel;
    node->labelLen = splitLength;
    node->freq = 0;
    node->firstChild = suffixNode;
}

// Merge a node with its only child (the reverse of splitEdge).
static void mergeWithChild(Node* parentNode) {
    Node* onlyChild = parentNode->firstChild;
    int mergedLabelLength = parentNode->labelLen + onlyChild->labelLen;
    char* mergedLabel = new char[mergedLabelLength + 1];
    for (int letterIndex = 0; letterIndex < parentNode->labelLen; letterIndex++)
        mergedLabel[letterIndex] = parentNode->label[letterIndex];
    for (int letterIndex = 0; letterIndex < onlyChild->labelLen; letterIndex++)
        mergedLabel[parentNode->labelLen + letterIndex] = onlyChild->label[letterIndex];
    mergedLabel[mergedLabelLength] = '\0';

    delete[] parentNode->label;
    parentNode->label = mergedLabel;
    parentNode->labelLen = mergedLabelLength;
    parentNode->freq = onlyChild->freq;
    parentNode->firstChild = onlyChild->firstChild;   // parent keeps its own nextSibling

    delete[] onlyChild->label;
    delete onlyChild;
}

// Node whose full path is exactly word (must end on a node boundary), else nullptr.
static Node* findNode(Node* startNode, const char* word) {
    int wordLength = strlen(word);
    Node* currentNode = startNode;
    int matchedLength = 0;
    while (matchedLength < wordLength) {
        Node* childNode = currentNode->firstChild;
        while (childNode != nullptr && childNode->label[0] < word[matchedLength])
            childNode = childNode->nextSibling;
        if (childNode == nullptr || childNode->label[0] != word[matchedLength])
            return nullptr;
        if (commonLen(childNode->label, childNode->labelLen, word + matchedLength) <
            childNode->labelLen) return nullptr;
        matchedLength += childNode->labelLen;
        currentNode = childNode;
    }
    return currentNode;
}

// ======================================================================
// Trie: construction, insert, lookup, bump, erase
// ======================================================================

Trie::Trie() { root = makeNode("", 0, 0); }
Trie::~Trie() { freeSubtree(root); }

bool Trie::insert(const char* word, int frequency) {
    if (!isValidWord(word) || frequency <= 0) return false;
    int wordLength = strlen(word);
    Node* currentNode = root;
    int matchedLength = 0;

    while (true) {
        // Find the first child whose initial letter is at least the next word letter.
        Node* previousSibling = nullptr;
        Node* childNode = currentNode->firstChild;
        while (childNode != nullptr && childNode->label[0] < word[matchedLength]) {
            previousSibling = childNode;
            childNode = childNode->nextSibling;
        }

        // No child starts with the next word letter: add a leaf in sorted position.
        if (childNode == nullptr || childNode->label[0] != word[matchedLength]) {
            Node* newLeaf = makeNode(word + matchedLength,
                                     wordLength - matchedLength, frequency);
            newLeaf->nextSibling = childNode;
            if (previousSibling == nullptr) currentNode->firstChild = newLeaf;
            else                            previousSibling->nextSibling = newLeaf;
            return true;
        }

        // A child matches the first letter; check how much of its label matches.
        int commonLength = commonLen(childNode->label, childNode->labelLen,
                                     word + matchedLength);
        if (commonLength < childNode->labelLen) splitEdge(childNode, commonLength);

        matchedLength += commonLength;
        if (matchedLength == wordLength) {
            childNode->freq = frequency;
            return true;
        }
        currentNode = childNode;
    }
}

int Trie::getFreq(const char* word) const {
    if (!isValidWord(word)) return 0;
    const Node* matchingNode = findNode(root, word);
    return (matchingNode != nullptr) ? matchingNode->freq : 0;
}

bool Trie::contains(const char* word) const { return getFreq(word) > 0; }

bool Trie::bump(const char* word) {
    if (!isValidWord(word)) return false;
    Node* matchingNode = findNode(root, word);
    if (matchingNode == nullptr || matchingNode->freq == 0) return false;
    matchingNode->freq++;
    return true;
}

bool Trie::erase(const char* word) {
    if (!isValidWord(word)) return false;
    int wordLength = strlen(word);

    // Remember the target node, its parent, and its previous sibling while descending.
    Node* parentNode = nullptr;
    Node* previousSibling = nullptr;
    Node* targetNode = nullptr;
    Node* currentNode = root;
    int matchedLength = 0;
    while (matchedLength < wordLength) {
        Node* previousChild = nullptr;
        Node* childNode = currentNode->firstChild;
        while (childNode != nullptr && childNode->label[0] < word[matchedLength]) {
            previousChild = childNode;
            childNode = childNode->nextSibling;
        }
        if (childNode == nullptr || childNode->label[0] != word[matchedLength]) return false;
        if (commonLen(childNode->label, childNode->labelLen, word + matchedLength) <
            childNode->labelLen) return false;
        parentNode = currentNode;
        previousSibling = previousChild;
        targetNode = childNode;
        matchedLength += childNode->labelLen;
        currentNode = childNode;
    }
    if (targetNode == nullptr || targetNode->freq == 0) return false;

    targetNode->freq = 0;

    if (targetNode->firstChild == nullptr) {
        // leaf: remove it from the parent's child list
        if (previousSibling == nullptr) parentNode->firstChild = targetNode->nextSibling;
        else                            previousSibling->nextSibling = targetNode->nextSibling;
        delete[] targetNode->label;
        delete targetNode;
        // the parent may now be a non-word with a single child: merge them
        if (parentNode != root && parentNode->freq == 0 &&
            parentNode->firstChild != nullptr &&
            parentNode->firstChild->nextSibling == nullptr)
            mergeWithChild(parentNode);
    } else if (targetNode->firstChild->nextSibling == nullptr) {
        // non-word with exactly one child: merge them
        mergeWithChild(targetNode);
    }
    // else: 2+ children, it stays as a branch point
    return true;
}

// ======================================================================
// complete(prefix, maxMatches)
// ======================================================================

// DFS over a subtree. currentWordBuffer holds the path spelled so far.
static void collect(const Node* node, char* currentWordBuffer, int wordLength,
                    int maxMatches, Match matches[], int& matchCount) {
    if (node->freq > 0)
        offerMatch(matches, matchCount, maxMatches, currentWordBuffer, node->freq, 0);
    for (const Node* childNode = node->firstChild; childNode != nullptr;
         childNode = childNode->nextSibling) {
        for (int labelIndex = 0; labelIndex < childNode->labelLen; labelIndex++)
            currentWordBuffer[wordLength + labelIndex] = childNode->label[labelIndex];
        currentWordBuffer[wordLength + childNode->labelLen] = '\0';
        collect(childNode, currentWordBuffer, wordLength + childNode->labelLen,
                maxMatches, matches, matchCount);
    }
}

int Trie::complete(const char* prefix, int maxMatches, Match matches[]) const {
    int prefixLength = strlen(prefix);
    if (maxMatches <= 0 || (prefixLength > 0 && !isValidWord(prefix))) return 0;

    char currentWordBuffer[MAXLEN + 2];
    currentWordBuffer[0] = '\0';
    int wordLength = 0;
    int matchedPrefixLength = 0;
    const Node* subtreeRoot = root;

    while (matchedPrefixLength < prefixLength) {
        const Node* childNode = subtreeRoot->firstChild;
        while (childNode != nullptr &&
               childNode->label[0] < prefix[matchedPrefixLength])
            childNode = childNode->nextSibling;
        if (childNode == nullptr ||
            childNode->label[0] != prefix[matchedPrefixLength]) return 0;

        int commonLength = commonLen(childNode->label, childNode->labelLen,
                                     prefix + matchedPrefixLength);
        // mismatch inside the label before the prefix ended: nothing matches
        if (commonLength < childNode->labelLen &&
            matchedPrefixLength + commonLength < prefixLength) return 0;

        // either the whole label matched, or the prefix ended in the middle of it
        for (int labelIndex = 0; labelIndex < childNode->labelLen; labelIndex++)
            currentWordBuffer[wordLength + labelIndex] = childNode->label[labelIndex];
        wordLength += childNode->labelLen;
        currentWordBuffer[wordLength] = '\0';
        matchedPrefixLength += commonLength;
        subtreeRoot = childNode;
    }

    int matchCount = 0;
    collect(subtreeRoot, currentWordBuffer, wordLength,
            maxMatches, matches, matchCount);
    return matchCount;
}

// ======================================================================
// suggest(inputWord, maxEditDistance, maxMatches) - Levenshtein DFS
// ======================================================================

// currentRow is the DP row after appending currentLetter to the trie path.
static void computeRow(const int* previousRow, int* currentRow, char currentLetter,
                       const char* inputWord, int inputWordLength, int wordLength) {
    currentRow[0] = wordLength;
    for (int prefixLength = 1; prefixLength <= inputWordLength; prefixLength++) {
        int substitutionCost =
            (inputWord[prefixLength - 1] == currentLetter) ? 0 : 1;
        int minimumDistance =
            previousRow[prefixLength - 1] + substitutionCost;
        if (previousRow[prefixLength] + 1 < minimumDistance)
            minimumDistance = previousRow[prefixLength] + 1;
        if (currentRow[prefixLength - 1] + 1 < minimumDistance)
            minimumDistance = currentRow[prefixLength - 1] + 1;
        currentRow[prefixLength] = minimumDistance;
    }
}

// distanceRows[length] stores distances for the first length letters of the current path.
static void walk(const Node* node, int wordLength, char* currentWordBuffer,
                 const char* inputWord, int inputWordLength, int maxEditDistance,
                 int maxMatches, Match matches[], int& matchCount,
                 int (*distanceRows)[MAXLEN + 1]) {
    currentWordBuffer[wordLength] = '\0';
    if (node->freq > 0 &&
        distanceRows[wordLength][inputWordLength] <= maxEditDistance) {
        offerMatch(matches, matchCount, maxMatches, currentWordBuffer, node->freq,
                   distanceRows[wordLength][inputWordLength]);
    }

    for (const Node* childNode = node->firstChild; childNode != nullptr;
         childNode = childNode->nextSibling) {
        int currentWordLength = wordLength;
        bool subtreeViable = true;
        for (int labelIndex = 0; labelIndex < childNode->labelLen && subtreeViable;
             labelIndex++) {
            currentWordBuffer[currentWordLength] = childNode->label[labelIndex];
            computeRow(distanceRows[currentWordLength],
                       distanceRows[currentWordLength + 1],
                       childNode->label[labelIndex], inputWord, inputWordLength,
                       currentWordLength + 1);
            currentWordLength++;
            int minimumRowDistance = distanceRows[currentWordLength][0];
            for (int prefixLength = 1; prefixLength <= inputWordLength; prefixLength++)
                if (distanceRows[currentWordLength][prefixLength] < minimumRowDistance)
                    minimumRowDistance = distanceRows[currentWordLength][prefixLength];
            if (minimumRowDistance > maxEditDistance) subtreeViable = false;
        }
        if (subtreeViable) {
            walk(childNode, currentWordLength, currentWordBuffer, inputWord,
                 inputWordLength, maxEditDistance, maxMatches, matches, matchCount,
                 distanceRows);
        }
    }
}

int Trie::suggest(const char* inputWord, int maxEditDistance,
                  int maxMatches, Match matches[]) const {
    if (maxMatches <= 0 || maxEditDistance < 0 || !isValidWord(inputWord)) return 0;
    int inputWordLength = strlen(inputWord);

    int distanceRows[MAXLEN + 2][MAXLEN + 1];
    for (int prefixLength = 0; prefixLength <= inputWordLength; prefixLength++)
        distanceRows[0][prefixLength] = prefixLength;

    char currentWordBuffer[MAXLEN + 2];
    int matchCount = 0;
    walk(root, 0, currentWordBuffer, inputWord, inputWordLength, maxEditDistance,
         maxMatches, matches, matchCount, distanceRows);
    return matchCount;
}

// ======================================================================
// Loading, statistics, invariant checks, printing
// ======================================================================

int Trie::loadFile(const char* path) {
    ifstream inputFile(path);
    if (!inputFile) return -1;
    char lineBuffer[256];
    int loadedWordCount = 0;
    while (inputFile.getline(lineBuffer, 256)) {
        int lineIndex = 0;
        while (lineBuffer[lineIndex] == ' ' || lineBuffer[lineIndex] == '\t') lineIndex++;
        char parsedWord[MAXLEN + 2];
        int wordLength = 0;
        while (lineBuffer[lineIndex] != '\0' && lineBuffer[lineIndex] != ' ' &&
               lineBuffer[lineIndex] != '\t' && lineBuffer[lineIndex] != '\r' &&
               wordLength < MAXLEN + 1) {
            char character = lineBuffer[lineIndex];
            if (character >= 'A' && character <= 'Z')
                character = character - 'A' + 'a';
            parsedWord[wordLength++] = character;
            lineIndex++;
        }
        parsedWord[wordLength] = '\0';
        while (lineBuffer[lineIndex] == ' ' || lineBuffer[lineIndex] == '\t') lineIndex++;
        int frequency = atoi(lineBuffer + lineIndex);
        if (frequency <= 0) frequency = 1;
        if (insert(parsedWord, frequency)) loadedWordCount++;
    }
    return loadedWordCount;
}

static void stats(const Node* node, int& nodeCount, int& wordCount,
                  long long& totalMemoryBytes) {
    nodeCount++;
    if (node->freq > 0) wordCount++;
    totalMemoryBytes += (long long)sizeof(Node) + node->labelLen + 1;
    for (const Node* childNode = node->firstChild; childNode != nullptr;
         childNode = childNode->nextSibling) {
        stats(childNode, nodeCount, wordCount, totalMemoryBytes);
    }
}

int Trie::wordCount() const {
    int totalNodeCount = 0;
    int totalWordCount = 0;
    long long totalMemoryBytes = 0;
    stats(root, totalNodeCount, totalWordCount, totalMemoryBytes);
    return totalWordCount;
}

int Trie::nodeCount() const {
    int totalNodeCount = 0;
    int totalWordCount = 0;
    long long totalMemoryBytes = 0;
    stats(root, totalNodeCount, totalWordCount, totalMemoryBytes);
    return totalNodeCount - 1;
}

long long Trie::memoryBytes() const {
    int totalNodeCount = 0;
    int totalWordCount = 0;
    long long totalMemoryBytes = 0;
    stats(root, totalNodeCount, totalWordCount, totalMemoryBytes);
    return totalMemoryBytes;
}

static bool check(const Node* node, bool isRoot) {
    if (isRoot) {
        if (node->labelLen != 0 || node->freq != 0) return false;
    } else {
        if (node->labelLen < 1 || (int)strlen(node->label) != node->labelLen) return false;
        for (int labelIndex = 0; labelIndex < node->labelLen; labelIndex++)
            if (node->label[labelIndex] < 'a' || node->label[labelIndex] > 'z')
                return false;
        if (node->freq < 0) return false;
    }
    int childCount = 0;
    char previousChildInitial = '\0';
    for (const Node* childNode = node->firstChild; childNode != nullptr;
         childNode = childNode->nextSibling) {
        if (childNode->labelLen < 1) return false;
        // sorted by first letter and all first letters different
        if (childCount > 0 && childNode->label[0] <= previousChildInitial) return false;
        previousChildInitial = childNode->label[0];
        childCount++;
        if (!check(childNode, false)) return false;
    }
    // a non-root, non-word node must be a real branch point
    if (!isRoot && node->freq == 0 && childCount < 2) return false;
    return true;
}

bool Trie::checkInvariants() const { return check(root, true); }

// Draws the tree with branch lines. prefix holds the "|   " / "    " columns of the
// ancestors (prefixLength characters long); the last child gets "`-- ".
static void printNode(const Node* node, char* branchPrefix, int prefixLength) {
    for (const Node* childNode = node->firstChild; childNode != nullptr;
         childNode = childNode->nextSibling) {
        bool isLastChild = (childNode->nextSibling == nullptr);
        cout << branchPrefix << (isLastChild ? "`-- " : "|-- ") << childNode->label;
        if (childNode->freq > 0) cout << " (" << childNode->freq << ")";
        cout << "\n";

        const char* childPrefixExtension = isLastChild ? "    " : "|   ";
        for (int extensionIndex = 0; extensionIndex < 4; extensionIndex++)
            branchPrefix[prefixLength + extensionIndex] =
                childPrefixExtension[extensionIndex];
        branchPrefix[prefixLength + 4] = '\0';
        printNode(childNode, branchPrefix, prefixLength + 4);
        branchPrefix[prefixLength] = '\0';
    }
}

void Trie::print() const {
    char branchPrefix[4 * MAXLEN + 8];
    branchPrefix[0] = '\0';
    cout << "(root)\n";
    printNode(root, branchPrefix, 0);
}