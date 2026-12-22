#include "radix_tree.hpp"
#include <iostream>

using namespace ta6404;

int main() {
    RadixTree radix;
    radix.insert("cart", 20);

    std::cout << "After insert(\"cart\", 20):\n";
    std::cout << radix.debug_dump();
}
