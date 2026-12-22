#include "trie.hpp"
#include "radix_tree.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <filesystem>
using namespace ta6404;

static std::unique_ptr<Index> make_index(const std::string& name) {
    if (name == "trie") return std::make_unique<StandardTrie>();
    return std::make_unique<RadixTree>();
}
static std::uint64_t inspections(Index& index, const std::string& key, bool expected) {
    index.reset_stats();
    index.set_instrumentation(true);
    if (index.contains(key) != expected) throw std::runtime_error("unexpected lookup");
    index.set_instrumentation(false);
    return index.stats().sibling_inspections;
}
int main(int argc, char** argv) {
    const auto root = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::current_path();
    std::filesystem::create_directories(root / "results");
    std::ofstream out(root / "results/sibling_rank_scaling.csv");
    if (!out) return 1;
    out << "structure,degree,depth,best_inspections,uniform_mean_inspections,uniform_expected,worst_inspections,worst_expected,late_miss_inspections\n";
    for (const std::string name : {"trie", "radix"}) {
        for (unsigned d : {2,4,8,16,32,64}) {
            auto index = make_index(name);
            // Reverse insertion order tests sorted links, not pre-sorted input.
            for (unsigned r = d; r > 0; --r) index->insert(std::string(1, char(33 + r)));
            const auto best = inspections(*index, "!", false);
            std::uint64_t sum = 0;
            for (unsigned r = 1; r <= d; ++r) {
                auto count = inspections(*index, std::string(1, char(33 + r)), true);
                if (count != r) throw std::runtime_error("rank inspection mismatch");
                sum += count;
            }
            const auto worst = inspections(*index, "~", false);
            const double mean = double(sum) / d;
            if (best != 1 || mean != (d+1)/2.0 || worst != d) throw std::runtime_error("rank bound mismatch");
            out << name << ',' << d << ",1," << best << ',' << mean << ',' << (d+1)/2.0 << ',' << worst << ',' << d << ',' << worst << '\n';
            // Each depth has d children. The last one continues the path; all
            // endpoints are terminal, so Radix cannot compress these branches.
            for (unsigned m : {4,8,16,32}) {
                auto deep = make_index(name);
                std::string path;
                for (unsigned j = 0; j < m; ++j) {
                    for (unsigned r = 1; r <= d; ++r) deep->insert(path + char(33+r));
                    path += char(33+d);
                }
                const auto count = inspections(*deep, path, true);
                const auto early = inspections(*deep, "!" + path, false);
                const auto late = inspections(*deep, path.substr(0, path.size()-1) + "~", false);
                if (count != std::uint64_t(m)*d || late != count || early != 1) throw std::runtime_error("depth-degree bound mismatch");
                out << name << ',' << d << ',' << m << ',' << early << ",,," << count << ',' << m*d << ',' << late << '\n';
            }
        }
    }
    std::cout << "Sibling rank and depth-degree measurements: " << (root / "results/sibling_rank_scaling.csv") << '\n';
}
