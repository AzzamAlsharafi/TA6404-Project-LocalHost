#include "trie.hpp"
#include "radix_tree.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace ta6404;
static void require(bool ok, const std::string& message) { if (!ok) throw std::runtime_error(message); }
static std::string one_symbol_key(int rank) { return std::string(1, static_cast<char>('a' + rank - 1)); }

template <typename Tree>
static void check_fanout(Tree& tree, int degree, const std::string& structure, std::ofstream& csv) {
    for (int i = 0; i < degree; ++i) tree.insert(one_symbol_key(i + 1), i + 1);
    std::uint64_t total_inspections = 0, total_comparisons = 0;
    for (int rank = 1; rank <= degree; ++rank) {
        tree.reset_stats(); tree.set_instrumentation(true);
        require(tree.contains(one_symbol_key(rank)), structure + " successful fanout lookup");
        const auto stats = tree.stats();
        require(stats.sibling_inspections == static_cast<std::uint64_t>(rank), structure + " rank must equal sibling inspections");
        total_inspections += stats.sibling_inspections;
        total_comparisons += stats.character_comparisons;
    }
    tree.set_instrumentation(false);
    const double observed = static_cast<double>(total_inspections) / degree;
    const double expected = static_cast<double>(degree + 1) / 2.0;
    require(std::abs(observed - expected) < 1e-12, structure + " uniform-rank mean must equal (d+1)/2");
    csv << structure << ",uniform_success_rank," << degree << ',' << total_inspections << ',' << observed << ',' << expected << ',' << degree << ',' << total_comparisons << "\n";

    tree.reset_stats(); tree.set_instrumentation(true);
    require(!tree.contains("`"), structure + " best miss before first sibling");
    auto best = tree.stats();
    require(best.character_comparisons == 1, structure + " first miss symbol count");
    require(best.sibling_inspections == 1, structure + " best miss inspects first sibling only");
    csv << structure << ",best_miss_before_first," << degree << ',' << best.sibling_inspections << ',' << best.sibling_inspections << ",1,1," << best.character_comparisons << "\n";

    tree.reset_stats();
    require(!tree.contains("{"), structure + " worst miss after last sibling");
    auto worst = tree.stats();
    require(worst.character_comparisons == 1, structure + " last miss symbol count");
    require(worst.sibling_inspections == static_cast<std::uint64_t>(degree), structure + " worst miss scans all siblings");
    csv << structure << ",worst_miss_after_last," << degree << ',' << worst.sibling_inspections << ',' << worst.sibling_inspections << ',' << degree << ",1," << worst.character_comparisons << "\n";
    tree.set_instrumentation(false);
}

static void check_multilevel_worst_case(std::ofstream& csv) {
    StandardTrie trie; RadixTree radix;
    const int degree = 26, depth = 4;
    std::string path;
    for (int level = 0; level < depth; ++level) {
        for (int c = 0; c < degree; ++c) {
            const char symbol = static_cast<char>('a' + c);
            trie.insert(path + symbol); radix.insert(path + symbol);
        }
        path.push_back('z');
    }
    for (Index* index : std::vector<Index*>{&trie, &radix}) {
        index->reset_stats(); index->set_instrumentation(true);
        require(index->contains(path), "multi-level worst-rank successful lookup");
        const auto hit = index->stats();
        require(hit.sibling_inspections == static_cast<std::uint64_t>(degree * depth), "worst-rank path scans d siblings at each of m levels");
        csv << (index == &trie ? "standard_trie" : "radix_tree") << ",multilevel_worst_rank_success," << degree << ',' << hit.sibling_inspections << ',' << static_cast<double>(hit.sibling_inspections) / depth << ',' << degree << ',' << depth << ',' << hit.character_comparisons << "\n";
        index->reset_stats();
        require(!index->contains(path + "{"), "late mismatch after worst-rank path");
        const auto miss = index->stats();
        require(miss.sibling_inspections == static_cast<std::uint64_t>(degree * depth), "late mismatch retains d sibling scans at each matched level");
        index->set_instrumentation(false);
    }
}

int main(int argc, char** argv) {
    try {
        const std::string output = argc > 1 ? argv[1] : "sibling_rank_validation.csv";
        std::ofstream csv(output);
        if (!csv) throw std::runtime_error("cannot write sibling-rank validation CSV");
        csv << "structure,scenario,degree,total_sibling_inspections,observed_mean,expected_mean,query_count,character_comparisons\n";
        for (int degree : {2, 4, 8, 16, 26}) {
            StandardTrie trie; RadixTree radix;
            check_fanout(trie, degree, "standard_trie", csv);
            check_fanout(radix, degree, "radix_tree", csv);
        }
        check_multilevel_worst_case(csv);
        std::cout << "SIBLING RANK VALIDATION PASS: uniform-rank mean equals (d+1)/2 for d=2,4,8,16,26; best and worst sibling scans verified; multi-level O(m*sigma) path verified.\n";
        std::cout << "CSV: " << output << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "SIBLING RANK VALIDATION FAIL: " << e.what() << '\n';
        return 1;
    }
}
