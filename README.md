# Autocomplete and Autocorrect Engine

A C++ word engine built on a **radix trie**. It suggests completions for a prefix ranked by usage, and corrects misspelled words by edit distance. It uses only raw arrays, pointers and structs, with no standard containers.

## Features

- **Autocomplete:** top matches for a typed prefix, ranked by frequency
- **Autocorrect:** dictionary words within a set number of edits (plain Levenshtein)
- **Dictionary editing:** add, erase and frequency update (bump) of words
- **File loading:** one word per line, with an optional frequency
- **Tree view and statistics:** node count, memory use and invariant check

## Repository Structure

```
autocomplete-trie/
├── trie.h            # Node, Match and Trie declarations
├── trie.cpp          # Trie operations
├── main.cpp          # Interactive menu
├── tests.cpp         # Unit and randomized tests
├── bench.cpp         # Comparison with two other structures
└── sample_words.txt  # Test data for option 5 (Load file)
```

## Build and Run

```bash
g++ -std=c++11 -O2 -Wall -Wextra main.cpp trie.cpp -o autocomplete
./autocomplete

g++ -std=c++11 -O2 -Wall -Wextra tests.cpp trie.cpp -o tests && ./tests
g++ -std=c++11 -O2 -Wall -Wextra bench.cpp trie.cpp -o bench && ./bench
```

## Limitations

- Only lowercase `a` to `z` are accepted, with a maximum word length of 50.
- Autocomplete collects all matches before ranking, because there is no top-k cache.
