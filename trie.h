// trie.h - radix trie with linked-list children (autocomplete + autocorrect)
//
// Rules followed: no vector / string / other library types. Only primitives,
// raw arrays, pointers, structs, new/delete, <cstring>, <iostream>, <fstream>, <ctime>.
#ifndef TRIE_H
#define TRIE_H

const int MAXLEN = 50;           // longest word we store (letters a-z only)

// One node = one edge label + the word info at its end.
//   label        : the letters on the edge INTO this node (heap array, ends with '\0')
//   labelLen     : number of letters in label
//   freq         : 0 = not a word end, > 0 = a stored word with this frequency
//   firstChild   : go DOWN  (first child, children are sorted by first letter)
//   nextSibling  : go RIGHT (next child of the same parent)
struct Node {
    char* label;
    int   labelLen;
    int   freq;
    Node* firstChild;
    Node* nextSibling;
};

// One result of complete() or suggest().
struct Match {
    char word[MAXLEN + 1];
    int  freq;
    int  dist;                   // edit distance (0 for complete())
};

// True if w is 1..MAXLEN letters, all in a-z.
bool isValidWord(const char* w);

// Ordering of results: smaller dist first, then higher freq, then alphabetical.
bool matchBetter(const Match& a, const Match& b);

// Keep the best k matches in out[] (sorted best-first). n = how many are stored now.
void offerMatch(Match out[], int& n, int k, const char* word, int freq, int dist);

class Trie {
public:
    Trie();
    ~Trie();

    bool insert(const char* word, int freq);   // freq >= 1; overwrites if word exists
    bool contains(const char* word) const;
    int  getFreq(const char* word) const;      // 0 if not a word
    bool bump(const char* word);               // freq + 1, false if not a word
    bool erase(const char* word);              // false if not a word

    // Up to k words starting with prefix, best first. Returns how many. out needs room for k.
    int complete(const char* prefix, int k, Match out[]) const;

    // Up to k words within maxEdits (plain Levenshtein), best first. Returns how many.
    int suggest(const char* typo, int maxEdits, int k, Match out[]) const;

    int  loadFile(const char* path);           // lines: "word" or "word freq". -1 if unreadable
    int  wordCount() const;
    int  nodeCount() const;                    // not counting the root
    long long memoryBytes() const;             // Node structs + label arrays
    bool checkInvariants() const;
    void print() const;

private:
    Node* root;
    Trie(const Trie&);                         // no copying
    Trie& operator=(const Trie&);
};

#endif
