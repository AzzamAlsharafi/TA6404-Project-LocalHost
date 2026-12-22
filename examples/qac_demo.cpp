#include "trie.hpp"
#include "radix_tree.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ta6404;

// A short demonstration using the same index classes as the benchmark.
int main(int argc, char** argv) {
    try {
        if (argc > 2) {
            std::cerr << "Usage: qac_demo [prefix]\n";
            return 2;
        }
        const std::string prefix = argc == 2 ? argv[1] : "ca";
        const std::vector<WeightedKey> words = {
            {"cart", 20}, {"car", 10}, {"cat", 15},
            {"catalog", 8}, {"dog", 5}
        };
        StandardTrie trie;
        RadixTree radix;
        for (const auto& word : words) {
            trie.insert(word.first, word.second);
            radix.insert(word.first, word.second);
        }

        std::cout << "Query auto-completion: Standard Trie vs Radix Tree\n"
                  << "Dictionary: cart, car, cat, catalog, dog\n\n";
        std::cout << "1. Prefix: " << prefix << '\n';
        const auto suggestions = trie.top_k(prefix, 3);
        if (suggestions != radix.top_k(prefix, 3))
            throw std::runtime_error("different query results");
        for (const auto& item : suggestions)
            std::cout << "   " << item.first << " (weight " << item.second << ")\n";
        if (suggestions.empty()) std::cout << "   No matches\n";
        std::cout << "   Both trees return the same suggestions.\n\n";

        std::cout << "2. Explicit nodes (excluding root)\n"
                  << "   Standard Trie: " << trie.node_count() << '\n'
                  << "   Radix Tree:    " << radix.node_count() << '\n';
        const std::string long_key(128, 'x');
        StandardTrie chain;
        RadixTree compressed;
        for (Index* index : std::vector<Index*>{&chain, &compressed}) {
            index->insert(long_key);
            index->reset_stats();
            index->set_instrumentation(true);
            if (!index->contains(long_key)) throw std::runtime_error("lookup failed");
        }
        std::cout << "   On a 128-symbol key:\n"
                  << "   Character checks: " << chain.stats().character_comparisons
                  << " vs " << compressed.stats().character_comparisons << '\n'
                  << "   Sibling scans:    " << chain.stats().sibling_inspections
                  << " vs " << compressed.stats().sibling_inspections << "\n\n";

        std::cout << "3. Delete 'car', keeping 'cart'\n";
        if (!trie.erase("car") || !radix.erase("car") ||
            trie.contains("car") || radix.contains("car") ||
            !trie.contains("cart") || !radix.contains("cart") ||
            !trie.validate_invariants() || !radix.validate_invariants())
            throw std::runtime_error("deletion or invariants failed");
        std::cout << "   Both trees preserve the descendant 'cart'.\n"
                  << "DEMO PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "DEMO FAIL: " << error.what() << '\n';
        return 1;
    }
}
