#include "trie.hpp"
#include "radix_tree.hpp"
#include <iostream>
#include <iomanip>
using namespace ta6404;
int main() {
    StandardTrie trie;
    RadixTree radix;
    for (Index* tree : {static_cast<Index*>(&trie), static_cast<Index*>(&radix)}) {
        for (const auto* key : {"dog", "apple", "cat", "bird"}) tree->insert(key);
    }
    std::cout << trie.debug_dump() << '\n' << radix.debug_dump() << '\n';
    std::cout << "query\tTrie siblings\tRadix siblings\n";
    for (const auto* q : {"!", "a", "b", "c", "d", "z", "dog"}) {
        trie.reset_stats(); radix.reset_stats();
        trie.set_instrumentation(true); radix.set_instrumentation(true);
        trie.prefix_exists(q); radix.prefix_exists(q);
        std::cout << q << '\t' << trie.stats().sibling_inspections << '\t' << radix.stats().sibling_inspections << '\n';
    }
}
