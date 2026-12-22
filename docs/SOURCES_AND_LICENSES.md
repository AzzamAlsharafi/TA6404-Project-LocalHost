# Sources and licenses

The C++ project is distributed under the MIT License (see `LICENSE`).

Implementation reference: [kephir4eg/trie](https://github.com/kephir4eg/trie), an MIT-licensed compressed-prefix trie; its source code is not included.

The Hunspell English spelling dictionary is bundled in `datasets/real/hunspell/` with its accompanying `COPYRIGHT.txt`. The loader strips affix flags, filters non-ASCII alphabetic headwords, lowercases and deduplicates without affix expansion. SCOWL: https://wordlist.sourceforge.net/.

The optional query-file adapter supports a background query file and tab-separated prefix/query pairs, following Park and Chiba, SIGIR 2017 (https://doi.org/10.1145/3077136.3080758). No external query-log data are included. The reported real-data experiment measures English vocabulary lookup.

The index and benchmark code use standard C++17. The C++ loader verifies fixed synthetic input checksums using SHA-256 (FIPS 180-4). Python checks all bundled input files for the full experiment; Matplotlib renders performance figures.
