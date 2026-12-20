// main.cpp - interactive autocomplete + autocorrect demo
#include <iostream>
#include <cstring>
#include <cstdlib>
#include "trie.h"
using namespace std;

// Read one line. Returns false at end of input.
bool readLine(const char* prompt, char* buf, int n) {
    cout << prompt;
    if (!cin.getline(buf, n)) {
        if (cin.eof()) return false;
        cin.clear();                    // line was too long: skip the rest of it
        cin.ignore(10000, '\n');
        buf[0] = '\0';
    }
    return true;
}

// lower-case the text and strip trailing spaces / '\r'
void clean(char* s) {
    for (char* p = s; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p = *p - 'A' + 'a';
    int n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\t')) s[--n] = '\0';
}

void typeWord(Trie& t) {
    char w[128];
    if (!readLine("Type a word or prefix: ", w, 128)) return;
    clean(w);
    if (!isValidWord(w)) {
        cout << "Use letters a-z only, 1 to " << MAXLEN << " letters.\n";
        return;
    }

    Match comp[5], fix[5], shown[10];
    int total = 0;

    int nc = t.complete(w, 5, comp);
    if (nc > 0) {
        cout << "Completions:\n";
        for (int i = 0; i < nc; i++) {
            shown[total++] = comp[i];
            cout << "  " << total << ") " << comp[i].word << "  (used " << comp[i].freq << "x)\n";
        }
    }

    if (!t.contains(w)) {               // autocorrect only for unknown words
        int nf = t.suggest(w, 2, 5, fix);
        bool header = false;
        for (int i = 0; i < nf; i++) {
            bool dup = false;           // skip words already listed as completions
            for (int j = 0; j < nc; j++)
                if (strcmp(fix[i].word, comp[j].word) == 0) dup = true;
            if (dup) continue;
            if (!header) { cout << "Did you mean:\n"; header = true; }
            shown[total++] = fix[i];
            cout << "  " << total << ") " << fix[i].word << "  (" << fix[i].dist
                 << " edit" << (fix[i].dist == 1 ? "" : "s") << ", used " << fix[i].freq << "x)\n";
        }
    }

    if (total == 0) {
        cout << "No suggestions. You can add it with option 2.\n";
        return;
    }

    char pick[16];
    if (!readLine("Pick a number (Enter = none): ", pick, 16)) return;
    int p = atoi(pick);
    if (p >= 1 && p <= total) {
        t.bump(shown[p - 1].word);
        cout << "Picked \"" << shown[p - 1].word << "\", now used "
             << t.getFreq(shown[p - 1].word) << "x.\n";
    }
}

void addWord(Trie& t) {
    char w[128], f[32];
    if (!readLine("New word: ", w, 128)) return;
    clean(w);
    if (!readLine("Frequency (Enter = 1): ", f, 32)) return;
    int freq = atoi(f);
    if (freq <= 0) freq = 1;
    if (t.insert(w, freq)) cout << "Added \"" << w << "\" with frequency " << freq << ".\n";
    else cout << "Not added: use letters a-z only, 1 to " << MAXLEN << " letters.\n";
}

void eraseWord(Trie& t) {
    char w[128];
    if (!readLine("Word to erase: ", w, 128)) return;
    clean(w);
    if (t.erase(w)) cout << "Erased \"" << w << "\".\n";
    else cout << "\"" << w << "\" is not in the dictionary.\n";
}

void loadWords(Trie& t) {
    char path[256];
    if (!readLine("File path (one word per line, optional frequency): ", path, 256)) return;
    int n = t.loadFile(path);
    if (n < 0) cout << "Could not open that file.\n";
    else cout << "Loaded " << n << " words.\n";
}

void showStats(const Trie& t) {
    cout << "Words: " << t.wordCount() << ", nodes: " << t.nodeCount()
         << ", memory: " << t.memoryBytes() << " bytes\n";
    cout << "Invariants: " << (t.checkInvariants() ? "OK" : "BROKEN") << "\n";
}

int main() {
    Trie t;
    const char* starter[] = {"car", "card", "care", "cat", "dot", "dog", "door",
                             "apple", "apply", "application", "apt", "banana"};
    const int startFreq[] = {5, 7, 4, 3, 2, 6, 3, 9, 4, 6, 1, 8};
    for (int i = 0; i < 12; i++) t.insert(starter[i], startFreq[i]);

    cout << "Autocomplete + autocorrect demo (starter dictionary loaded)\n";
    char line[64];
    while (true) {
        cout << "\n1) Type a word   2) Add word   3) Erase word\n"
                "4) Show tree     5) Load file   6) Stats    0) Exit\n";
        if (!readLine("> ", line, 64)) break;
        int choice = atoi(line);
        if (line[0] == '0') break;
        else if (choice == 1) typeWord(t);
        else if (choice == 2) addWord(t);
        else if (choice == 3) eraseWord(t);
        else if (choice == 4) t.print();
        else if (choice == 5) loadWords(t);
        else if (choice == 6) showStats(t);
        else cout << "Unknown option.\n";
    }
    cout << "Bye.\n";
    return 0;
}
