#include "trie.hpp"
#include "radix_tree.hpp"
#include <iostream>
#include <vector>

using namespace ta6404;

static void print_top_k(const std::vector<WeightedKey>& items) {
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) std::cout << ", ";
        std::cout << items[i].first << " (" << items[i].second << ')';
    }
    std::cout << '\n';
}

int main() {
    const std::vector<WeightedKey> words = {
        {"cart", 20}, {"car", 10}, {"cat", 15}, {"catalog", 8}, {"dog", 5}
    };

    StandardTrie trie;
    RadixTree radix;
    for (const auto& word : words) {
        trie.insert(word.first, word.second);
        radix.insert(word.first, word.second);
    }

    std::cout << "Standard Trie\n" << trie.debug_dump();
    std::cout << "Radix Tree\n" << radix.debug_dump();

    std::cout << "Exact lookup\n";
    for (const char* key : {"car", "cart", "cat", "catalog", "dog", "missing"}) {
        std::cout << key << ": Trie=" << std::boolalpha << trie.contains(key)
                  << ", Radix=" << radix.contains(key) << '\n';
    }

    std::cout << "\nTop-k for prefix \"ca\"\nTrie:  ";
    print_top_k(trie.top_k("ca", 3));
    std::cout << "Radix: ";
    print_top_k(radix.top_k("ca", 3));
}
