#include "trie.hpp"
#include <iostream>

using namespace ta6404;

int main() {
    StandardTrie trie;

    trie.insert("cart", 20);

    std::cout << "After insert(\"cart\", 20):\n";
    std::cout << trie.debug_dump();
}
