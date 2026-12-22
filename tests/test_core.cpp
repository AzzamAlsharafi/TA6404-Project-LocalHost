#include "trie.hpp"
#include "radix_tree.hpp"
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ta6404;

static int checks = 0;
static void require(bool condition, const std::string& message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}

static void common_operations(Index& index) {
    require(index.insert("car", 10), "insert car");
    require(index.insert("cart", 20), "insert cart");
    require(index.insert("cat", 15), "insert cat");
    require(index.insert("dog", 7), "insert dog");
    require(index.insert("do", 8), "insert do");
    require(!index.insert("car", 99), "duplicate insert updates, not adds");
    require(index.size() == 5, "size after duplicate");
    require(index.contains("car") && index.contains("cart") && index.contains("cat"), "exact lookup");
    require(!index.contains("ca") && !index.contains("cars"), "non-key lookup");
    const auto nodes_before_mid_edge_query = index.node_count();
    require(index.prefix_exists("ca"), "prefix exists, including a prefix ending inside a Radix edge");
    require(index.node_count() == nodes_before_mid_edge_query, "prefix query is read-only");
    require(index.prefix_exists("car"), "key is also prefix");
    require(!index.prefix_exists("cz"), "missing prefix");
    require(index.enumerate("ca") == std::vector<std::string>({"car", "cart", "cat"}), "prefix enumeration");
    require(index.enumerate("car") == std::vector<std::string>({"car", "cart"}), "prefix enumeration includes key");
    require(index.longest_prefix_match("cartwheel") == "cart", "longest prefix");
    require(index.longest_prefix_match("doormat") == "do", "longest prefix terminal parent");
    auto top = index.top_k("ca", 2);
    require(top.size() == 2 && top[0].first == "car" && top[1].first == "cart", "top-k weight order");
    require(index.erase("car"), "delete prefix key");
    require(!index.contains("car") && index.contains("cart"), "delete preserves descendant");
    require(index.erase("cart"), "delete descendant");
    require(!index.erase("cart"), "delete absent key");
    require(index.erase("do"), "delete parent terminal");
    require(index.contains("dog"), "delete parent preserves child");
    require(index.erase("dog"), "delete final child");
    require(index.size() == 1 && index.contains("cat"), "size after deletes");
}

static void unicode_operations(Index& index) {
    require(index.insert("中文", 3), "unicode insert");
    require(index.insert("中文测试", 5), "unicode nested insert");
    require(index.insert("中秋", 4), "unicode branch insert");
    require(index.contains("中文测试"), "unicode exact lookup");
    require(index.prefix_exists("中文测"), "unicode prefix inside compressed edge");
    require(index.enumerate("中文") == std::vector<std::string>({"中文", "中文测试"}), "unicode enumeration");
    require(index.longest_prefix_match("中文测试日") == "中文测试", "unicode longest prefix");
    require(index.erase("中文"), "unicode delete prefix");
    require(index.contains("中文测试"), "unicode delete keeps child");
}




static void topk_tie_breaking() {
    StandardTrie trie;
    RadixTree radix;
    for (Index* index : std::vector<Index*>{&trie, &radix}) {
        index->insert("apple", 10);
        index->insert("apricot", 10);
        index->insert("ape", 10);
        auto result = index->top_k("ap", 3);
        require(result.size() == 3, "top-k returns requested count");
        require(result[0].first == "ape" && result[1].first == "apple" && result[2].first == "apricot",
                "top-k ties break by ascending key");
        require(index->top_k("ap", 0).empty(), "top-k k=0 returns empty");
    }
}

static void radix_split_merge_counters() {
    RadixTree radix;
    radix.set_instrumentation(true);
    radix.insert("cart", 4);
    radix.insert("car", 3);   // split because the new key ends inside the old edge
    radix.insert("cat", 2);   // split at the shared "ca" prefix
    const auto split_count = radix.stats().edge_splits;
    require(split_count >= 1, "Radix insertion records edge splits");
    radix.reset_stats();
    require(radix.erase("car"), "delete key that creates a unary non-terminal node");
    require(radix.stats().edge_merges >= 1, "Radix deletion records edge merges");
    radix.set_instrumentation(false);
}

static void linear_symbol_work_and_compression() {
    for (std::size_t length : {8u, 32u, 128u}) {
        const std::string key(length, 'x');
        StandardTrie trie;
        RadixTree radix;
        trie.insert(key, 1);
        radix.insert(key, 1);
        trie.reset_stats(); radix.reset_stats();
        trie.set_instrumentation(true); radix.set_instrumentation(true);
        require(trie.contains(key), "long-key Standard Trie lookup");
        require(radix.contains(key), "long-key Radix lookup");
        const auto trie_stats = trie.stats();
        const auto radix_stats = radix.stats();
        trie.set_instrumentation(false); radix.set_instrumentation(false);
        require(trie_stats.character_comparisons == length, "Standard Trie symbol work is linear in m");
        require(radix_stats.character_comparisons == length, "Radix symbol work remains linear in m");
        require(trie.node_count() == length, "Standard Trie has one node per prefix");
        require(radix.node_count() == 1, "Radix compresses one non-branching path");
        require(trie_stats.node_visits == length && radix_stats.node_visits == 1,
                "Radix reduces explicit-node visits but not symbol comparisons");
    }
}

static void randomized_differential() {
    StandardTrie trie;
    RadixTree radix;
    std::map<std::string, int> oracle;
    std::mt19937 rng(20261204);
    const std::string alphabet = "abcd";
    for (int i = 0; i < 800; ++i) {
        int len = 1 + static_cast<int>(rng() % 10);
        std::string key;
        for (int j = 0; j < len; ++j) key.push_back(alphabet[rng() % alphabet.size()]);
        int weight = 1 + static_cast<int>(rng() % 1000);
        trie.insert(key, weight); radix.insert(key, weight); oracle[key] = weight;
    }
    require(trie.size() == oracle.size() && radix.size() == oracle.size(), "randomized key count");
    require(trie.node_count() == trie.label_char_count(), "standard trie node/prefix count");
    require(radix.node_count() <= 2 * radix.size() - 1, "radix node upper bound");
    for (const auto& item : oracle) {
        require(trie.contains(item.first) == radix.contains(item.first), "cross structure exact match");
        require(trie.contains(item.first), "oracle exact match");
    }
    for (int i = 0; i < 200; ++i) {
        std::string q;
        int len = 1 + static_cast<int>(rng() % 10);
        for (int j = 0; j < len; ++j) q.push_back(alphabet[rng() % alphabet.size()]);
        require(trie.prefix_exists(q) == radix.prefix_exists(q), "cross structure prefix match");
        require(trie.enumerate(q) == radix.enumerate(q), "cross structure enumeration");
        require(trie.longest_prefix_match(q) == radix.longest_prefix_match(q), "cross structure longest prefix");
    }
    int removed = 0;
    for (auto it = oracle.begin(); it != oracle.end() && removed < 100; ++it, ++removed) {
        require(trie.erase(it->first) == radix.erase(it->first), "cross structure delete result");
    }
    require(trie.size() == radix.size(), "cross structure size after deletes");
    require(radix.node_count() <= 2 * radix.size() - 1, "radix node bound after deletes");
}

int main() {
    try {
        StandardTrie trie;
        RadixTree radix;
        common_operations(trie);
        common_operations(radix);
        unicode_operations(trie);
        unicode_operations(radix);
        randomized_differential();
        linear_symbol_work_and_compression();
        radix_split_merge_counters();
        topk_tie_breaking();
        bool rejected = false;
        try { StandardTrie bad; bad.insert(""); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "empty key rejected by declared model");
        bool negative_rejected = false;
        try { StandardTrie bad; bad.insert("negative", -1); } catch (const std::invalid_argument&) { negative_rejected = true; }
        require(negative_rejected, "negative weight rejected");
        std::cout << "CORE TEST PASS: " << checks << " assertions\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL after " << checks << " checks: " << e.what() << '\n';
        return 1;
    }
}
