#include "trie.hpp"
#include <iostream>

using namespace ta6404;

int main() {
    StandardTrie trie;
    trie.insert("cart", 20);
    trie.insert("car", 10);
    trie.insert("cat", 15);

    std::cout << "Before deletion\n" << trie.debug_dump();

    trie.erase("cart");
    std::cout << "After erase(\"cart\")\n" << trie.debug_dump();

    trie.erase("car");
    std::cout << "After erase(\"car\")\n" << trie.debug_dump();
}
