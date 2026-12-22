# Implementation

Both data structures use ordered first-child/next-sibling navigation, implemented with one sorted `std::forward_list` per parent in `include/ordered_children.hpp`. Entries store the first symbol and either a child node pointer (Trie) or an edge label with its child pointer (Radix). Search walks from the first entry until a match, a larger symbol, or the end. Insertions link at the sorted position; removal unlinks the matching entry. Both structures use identical child-chain logic.

## Files and operations

| Operation | Standard Trie | Radix Tree |
|---|---|---|
| Insert | `src/trie_insert.cpp` | `src/radix_insert.cpp` |
| Query, prefix, enumerate, longest prefix | `src/trie_query.cpp` | `src/radix_query.cpp` |
| Delete | `src/trie_delete.cpp` | `src/radix_delete.cpp` |
| Node count, memory, invariants, dump | `src/trie_metrics.cpp` | `src/radix_metrics.cpp` |

Trie stores one node per nonempty prefix. Radix compresses nonbranching nonterminal paths; new branches split labels at their longest common prefix. Deleting a terminal preserves descendants; removal can merge a nonterminal unary node with its only child. Prefix search may terminate inside an edge. The common Top-k baseline collects weighted exact-prefix candidates in a single traversal (via `enumerate_weighted`) and ranks them by weight and key without re-traversing from the root. `RadixTree::estimated_bytes()` counts `sizeof(Node)`, sibling list entries, and separate heap label buffers only when a `std::u32string` label exceeds inline SSO capacity (avoiding double-counting inline SSO storage).

Sibling inspections count examined list entries, including ordered early stopping and additional update traversals for inserting/unlinking. Enumeration walks the sorted list directly rather than searching each child again. Node visits count parent-processing iterations (including the root during lookup); the query counter `character_comparisons` records attempted query symbols once each, including the first unsuccessful symbol, not the number of actual machine comparisons. A short exact query ending inside a Radix label compares only available symbols before rejecting it. A missing child counts one symbol attempt; each inspected sibling is counted separately. Update counters instead record transition/label work. The ranking helper counts prefix traversal and enumeration, not all ranking computations. The actual C++ API decodes all UTF-8 input before traversal. The constant first-symbol miss applies to the navigation phase, not that decoding.

The C++ experiment controller uses the same classes as examples, records measurements separately from counters, and exports statistics. Note that `rss_delta_kb` in `cpp_benchmarks.csv` reflects in-process `VmRSS` deltas after warm-up heap reuse; `benchmarks/peak_memory.cpp` provides the authoritative isolated-process baseline and peak RSS (`VmRSS` and `VmHWM` read from a single `/proc/self/status` snapshot). `benchmarks/sibling_benchmark.cpp` directly validates per-rank cost and the worst depth-degree product. The real vocabulary adapter also tests membership and positive prefixes. The C++ input loader verifies fixed synthetic input bytes before parsing, using embedded SHA-256 fingerprints; the full scripts independently verify all 50 inputs with Python, which also draws graphs. QAC pair files use TSV; a space-separated row is accepted at the first space run whose suffix begins with its prefix (ASCII case-insensitive). Invalid TSV or unmatched rows are counted as malformed.
