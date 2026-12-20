// main.cpp - interactive autocomplete + autocorrect demo
#include <iostream>
#include <cstring>
#include <cstdlib>
#include "trie.h"
using namespace std;

// Read one line. Returns false at end of input.
bool readLine(const char* prompt, char* buffer, int bufferCapacity) {
    cout << prompt;
    if (!cin.getline(buffer, bufferCapacity)) {
        if (cin.eof()) return false;
        cin.clear();                    // line was too long: skip the rest of it
        cin.ignore(10000, '\n');
        buffer[0] = '\0';
    }
    return true;
}

// lower-case the text and strip trailing spaces / '\r'
void clean(char* text) {
    for (char* character = text; *character; character++)
        if (*character >= 'A' && *character <= 'Z')
            *character = *character - 'A' + 'a';
    int textLength = strlen(text);
    while (textLength > 0 &&
           (text[textLength - 1] == ' ' || text[textLength - 1] == '\r' ||
            text[textLength - 1] == '\t')) {
        text[--textLength] = '\0';
    }
}

void typeWord(Trie& trie) {
    char inputWord[128];
    if (!readLine("Type a word or prefix: ", inputWord, 128)) return;
    clean(inputWord);
    if (!isValidWord(inputWord)) {
        cout << "Use letters a-z only, 1 to " << MAXLEN << " letters.\n";
        return;
    }

    Match completionMatches[5], correctionMatches[5], displayedMatches[10];
    int displayedMatchCount = 0;

    int completionCount = trie.complete(inputWord, 5, completionMatches);
    if (completionCount > 0) {
        cout << "Completions:\n";
        for (int matchIndex = 0; matchIndex < completionCount; matchIndex++) {
            displayedMatches[displayedMatchCount++] = completionMatches[matchIndex];
            cout << "  " << displayedMatchCount << ") "
                 << completionMatches[matchIndex].word << "  (used "
                 << completionMatches[matchIndex].freq << "x)\n";
        }
    }

    if (!trie.contains(inputWord)) {
        int correctionCount = trie.suggest(inputWord, 2, 5, correctionMatches);
        bool hasSuggestionHeader = false;
        for (int matchIndex = 0; matchIndex < correctionCount; matchIndex++) {
            bool alreadyShown = false;
            for (int completionIndex = 0; completionIndex < completionCount;
                 completionIndex++) {
                if (strcmp(correctionMatches[matchIndex].word,
                           completionMatches[completionIndex].word) == 0) {
                    alreadyShown = true;
                }
            }
            if (alreadyShown) continue;
            if (!hasSuggestionHeader) {
                cout << "Did you mean:\n";
                hasSuggestionHeader = true;
            }
            displayedMatches[displayedMatchCount++] = correctionMatches[matchIndex];
            cout << "  " << displayedMatchCount << ") "
                 << correctionMatches[matchIndex].word << "  ("
                 << correctionMatches[matchIndex].dist
                 << " edit" << (correctionMatches[matchIndex].dist == 1 ? "" : "s")
                 << ", used " << correctionMatches[matchIndex].freq << "x)\n";
        }
    }

    if (displayedMatchCount == 0) {
        cout << "No suggestions. You can add it with option 2.\n";
        return;
    }

    char selectionBuffer[16];
    if (!readLine("Pick a number (Enter = none): ", selectionBuffer, 16)) return;
    int selectedNumber = atoi(selectionBuffer);
    if (selectedNumber >= 1 && selectedNumber <= displayedMatchCount) {
        const char* selectedWord = displayedMatches[selectedNumber - 1].word;
        trie.bump(selectedWord);
        cout << "Picked \"" << selectedWord << "\", now used "
             << trie.getFreq(selectedWord) << "x.\n";
    }
}

void addWord(Trie& trie) {
    char wordBuffer[128], frequencyBuffer[32];
    if (!readLine("New word: ", wordBuffer, 128)) return;
    clean(wordBuffer);
    if (!readLine("Frequency (Enter = 1): ", frequencyBuffer, 32)) return;
    int frequency = atoi(frequencyBuffer);
    if (frequency <= 0) frequency = 1;
    if (trie.insert(wordBuffer, frequency))
        cout << "Added \"" << wordBuffer << "\" with frequency " << frequency << ".\n";
    else cout << "Not added: use letters a-z only, 1 to " << MAXLEN << " letters.\n";
}

void eraseWord(Trie& trie) {
    char wordBuffer[128];
    if (!readLine("Word to erase: ", wordBuffer, 128)) return;
    clean(wordBuffer);
    if (trie.erase(wordBuffer)) cout << "Erased \"" << wordBuffer << "\".\n";
    else cout << "\"" << wordBuffer << "\" is not in the dictionary.\n";
}

void loadWords(Trie& trie) {
    char path[256];
    if (!readLine("File path (one word per line, optional frequency): ", path, 256)) return;
    int loadedWordCount = trie.loadFile(path);
    if (loadedWordCount < 0) cout << "Could not open that file.\n";
    else cout << "Loaded " << loadedWordCount << " words.\n";
}

void showStats(const Trie& trie) {
    cout << "Words: " << trie.wordCount() << ", nodes: " << trie.nodeCount()
         << ", memory: " << trie.memoryBytes() << " bytes\n";
    cout << "Invariants: " << (trie.checkInvariants() ? "OK" : "BROKEN") << "\n";
}

int main() {
    Trie trie;
    const char* starterWords[] = {"car", "card", "care", "cat", "dot", "dog", "door",
                                  "apple", "apply", "application", "apt", "banana"};
    const int starterFrequencies[] = {5, 7, 4, 3, 2, 6, 3, 9, 4, 6, 1, 8};
    for (int wordIndex = 0; wordIndex < 12; wordIndex++)
        trie.insert(starterWords[wordIndex], starterFrequencies[wordIndex]);

    cout << "Autocomplete + autocorrect demo (starter dictionary loaded)\n";
    char inputBuffer[64];
    while (true) {
        cout << "\n1) Type a word   2) Add word   3) Erase word\n"
                "4) Show tree     5) Load file   6) Stats    0) Exit\n";
        if (!readLine("> ", inputBuffer, 64)) break;
        int menuChoice = atoi(inputBuffer);
        if (inputBuffer[0] == '0') break;
        else if (menuChoice == 1) typeWord(trie);
        else if (menuChoice == 2) addWord(trie);
        else if (menuChoice == 3) eraseWord(trie);
        else if (menuChoice == 4) trie.print();
        else if (menuChoice == 5) loadWords(trie);
        else if (menuChoice == 6) showStats(trie);
        else cout << "Unknown option.\n";
    }
    cout << "Bye.\n";
    return 0;
}
