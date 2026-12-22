#include "trie.hpp"
#include <iostream>
#include <vector>

using namespace ta6404;

int main() {
    StandardTrie trie;
    trie.insert("cart", 20);
    trie.insert("car", 10);
    trie.insert("cat", 15);

    std::cout << "After inserting cart, car and cat:\n";
    std::cout << trie.debug_dump();
    std::cout << "contains(\"car\"): " << std::boolalpha << trie.contains("car") << '\n';
    std::cout << "prefix_exists(\"ca\"): " << trie.prefix_exists("ca") << '\n';

    std::cout << "enumerate(\"ca\"): ";
    const auto keys = trie.enumerate("ca");
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (i) std::cout << ", ";
        std::cout << keys[i];
    }
    std::cout << '\n';

    std::cout << "longest_prefix_match(\"carpet\"): "
              << trie.longest_prefix_match("carpet") << '\n';
}
