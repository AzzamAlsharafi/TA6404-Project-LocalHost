#include "radix_tree.hpp"
#include <iostream>

using namespace ta6404;

int main() {
    RadixTree radix;
    radix.insert("cart", 20);
    radix.insert("car", 10);

    radix.reset_stats();
    radix.set_instrumentation(true);
    radix.insert("cat", 15);
    radix.set_instrumentation(false);

    std::cout << "After insert(\"cat\", 15):\n";
    std::cout << radix.debug_dump();
    std::cout << "edge_splits: " << radix.stats().edge_splits << '\n';
}
