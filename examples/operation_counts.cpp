#include "trie.hpp"
#include "radix_tree.hpp"
#include <iomanip>
#include <iostream>
#include <vector>

using namespace ta6404;

int main() {
    std::cout << std::left
              << std::setw(12) << "key_length"
              << std::setw(18) << "trie_compares"
              << std::setw(15) << "trie_visits"
              << std::setw(19) << "radix_compares"
              << std::setw(16) << "radix_visits" << '\n';

    for (std::size_t length : {8u, 32u, 128u}) {
        const std::string key(length, 'x');
        StandardTrie trie;
        RadixTree radix;
        trie.insert(key, 1);
        radix.insert(key, 1);

        trie.reset_stats();
        radix.reset_stats();
        trie.set_instrumentation(true);
        radix.set_instrumentation(true);

        trie.contains(key);
        radix.contains(key);
        const auto trie_stats = trie.stats();
        const auto radix_stats = radix.stats();

        trie.set_instrumentation(false);
        radix.set_instrumentation(false);

        std::cout << std::left
                  << std::setw(12) << length
                  << std::setw(18) << trie_stats.character_comparisons
                  << std::setw(15) << trie_stats.node_visits
                  << std::setw(19) << radix_stats.character_comparisons
                  << std::setw(16) << radix_stats.node_visits << '\n';
    }
}
