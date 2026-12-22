#include "trie.hpp"
#include "radix_tree.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ta6404;

static void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

static void functional_acceptance(Index& index) {
    check(index.insert("car", 10), "insert car");
    check(index.insert("cart", 20), "insert cart");
    check(index.insert("cat", 15), "insert cat");
    check(index.insert("do", 8), "insert do");
    check(index.insert("dog", 7), "insert dog");
    check(index.contains("car") && index.contains("cart"), "exact lookup");
    check(!index.contains("ca"), "non-terminal prefix is not an exact key");
    check(index.prefix_exists("ca"), "prefix lookup");
    check(index.enumerate("ca") == std::vector<std::string>({"car", "cart", "cat"}),
          "prefix enumeration");
    check(index.longest_prefix_match("cartwheel") == "cart", "longest-prefix match");
    check(index.erase("car"), "erase prefix key");
    check(!index.contains("car") && index.contains("cart"), "erase preserves descendant");
    check(index.erase("cart"), "erase descendant");
    check(index.erase("do") && index.contains("dog"), "erase terminal parent");
}

int main() {
    try {
        StandardTrie trie;
        RadixTree radix;
        functional_acceptance(trie);
        functional_acceptance(radix);

        const std::string key(128, 'x');
        StandardTrie long_trie;
        RadixTree long_radix;
        long_trie.insert(key);
        long_radix.insert(key);
        long_trie.reset_stats();
        long_radix.reset_stats();
        long_trie.set_instrumentation(true);
        long_radix.set_instrumentation(true);
        check(long_trie.contains(key) && long_radix.contains(key), "long exact lookup");
        const auto ts = long_trie.stats();
        const auto rs = long_radix.stats();
        check(ts.character_comparisons == 128 && rs.character_comparisons == 128,
              "both indexes compare all query symbols");
        check(ts.sibling_inspections == 128 && rs.sibling_inspections == 1,
              "Radix compression reduces sibling scans on a unary path");
        check(ts.node_visits == 128 && rs.node_visits == 1,
              "Radix compression reduces explicit-node visits");
        check(long_trie.node_count() == 128 && long_radix.node_count() == 1,
              "one-edge compression structure");

        long_trie.reset_stats();
        long_radix.reset_stats();
        check(!long_trie.contains("!" + key) && !long_radix.contains("!" + key),
              "best-case first-symbol miss");
        check(long_trie.stats().sibling_inspections == 1 && long_radix.stats().sibling_inspections == 1,
              "ordered early miss inspects one sibling");
        check(long_trie.stats().node_visits == 1 && long_radix.stats().node_visits == 1,
              "best-case miss has constant node visits");

        check(long_trie.stats().character_comparisons == 1 && long_radix.stats().character_comparisons == 1,
              "first-symbol miss counts one attempted symbol");

        long_trie.reset_stats();
        long_radix.reset_stats();
        check(!long_trie.contains(key.substr(0, 3)) && !long_radix.contains(key.substr(0, 3)),
              "short-prefix exact miss");
        check(long_trie.stats().character_comparisons == 3 && long_radix.stats().character_comparisons == 3,
              "short-prefix miss counts available symbols");
        check(long_trie.stats().node_visits == 3 && long_radix.stats().node_visits == 1,
              "short-prefix miss retains structural distinction");

        long_trie.reset_stats();
        long_radix.reset_stats();
        check(!long_trie.contains(key + "~") && !long_radix.contains(key + "~"),
              "late-mismatch miss");
        check(long_trie.stats().character_comparisons == 129 &&
              long_radix.stats().character_comparisons == 129,
              "late mismatch examines the full matched path");
        check(long_trie.stats().node_visits == 129 && long_radix.stats().node_visits == 2,
              "late mismatch distinguishes explicit-node traversal");

        long_trie.reset_stats(); long_radix.reset_stats();
        check(!long_trie.contains("xy") && !long_radix.contains("xy"), "short internal mismatch");
        check(long_trie.stats().character_comparisons == 2 && long_radix.stats().character_comparisons == 2,
              "short internal mismatch counts through mismatch");
        for (Index* index : std::vector<Index*>{&long_trie, &long_radix}) {
            index->reset_stats();
            check(index->prefix_exists("xxx") && index->stats().character_comparisons == 3, "short positive prefix");
            index->reset_stats();
            check(index->enumerate("!").empty() && index->stats().character_comparisons == 1, "enumeration miss count");
            index->reset_stats();
            check(index->longest_prefix_match("!").empty() && index->stats().character_comparisons == 1, "longest-prefix miss count");
        }

        StandardTrie short_trie; RadixTree short_radix;
        for (Index* index : std::vector<Index*>{&short_trie, &short_radix}) {
            index->insert("abcdef");
            index->set_instrumentation(true);
            index->reset_stats();
            check(!index->contains("abc") && index->stats().character_comparisons == 3,
                  "abc is a three-symbol exact miss for abcdef");
        }

        RadixTree split_merge;
        split_merge.set_instrumentation(true);
        split_merge.insert("cart");
        split_merge.insert("car");
        split_merge.insert("cat");
        check(split_merge.stats().edge_splits > 0, "edge split is recorded");
        split_merge.reset_stats();
        check(split_merge.erase("car"), "delete split key");
        check(split_merge.stats().edge_merges > 0, "edge merge is recorded");
        check(split_merge.validate_invariants(), "Radix structural invariants");

        std::cout << "ACCEPTANCE PASS: required operations, best/average/worst lookup paths, "
                     "character work, node visits, edge split/merge and invariants.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ACCEPTANCE FAIL: " << e.what() << '\n';
        return 1;
    }
}
