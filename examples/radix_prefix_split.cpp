#include "radix_tree.hpp"
#include <iostream>
#include <vector>

using namespace ta6404;

int main() {
    RadixTree radix;
    radix.insert("cart", 20);

    std::cout << "prefix_exists(\"ca\"): " << std::boolalpha
              << radix.prefix_exists("ca") << '\n';

    std::cout << "enumerate(\"ca\"): ";
    const auto keys = radix.enumerate("ca");
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (i) std::cout << ", ";
        std::cout << keys[i];
    }
    std::cout << "\n\n";

    radix.reset_stats();
    radix.set_instrumentation(true);
    radix.insert("car", 10);
    radix.set_instrumentation(false);

    std::cout << "After insert(\"car\", 10):\n";
    std::cout << radix.debug_dump();
    std::cout << "edge_splits: " << radix.stats().edge_splits << '\n';
}
