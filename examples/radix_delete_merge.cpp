#include "radix_tree.hpp"
#include <iostream>

using namespace ta6404;

int main() {
    RadixTree radix;
    radix.insert("cart", 20);
    radix.insert("car", 10);
    radix.insert("cat", 15);

    radix.reset_stats();
    radix.set_instrumentation(true);
    radix.erase("car");
    radix.set_instrumentation(false);

    std::cout << "After erase(\"car\"):\n";
    std::cout << radix.debug_dump();
    std::cout << "edge_merges: " << radix.stats().edge_merges << '\n';
    std::cout << "contains(\"car\"): " << std::boolalpha << radix.contains("car") << '\n';
    std::cout << "contains(\"cart\"): " << radix.contains("cart") << '\n';
    std::cout << "contains(\"cat\"): " << radix.contains("cat") << '\n';
}
