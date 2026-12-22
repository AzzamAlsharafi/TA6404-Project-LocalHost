#include "experiment_internal.hpp"
#include "trie.hpp"
#include "radix_tree.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <numeric>
#include <sstream>

namespace ta6404::experiment {

using Clock = std::chrono::steady_clock;

std::unique_ptr<Index> make_index(const std::string& name) {
    if (name == "trie") return std::make_unique<StandardTrie>();
    if (name == "radix") return std::make_unique<RadixTree>();
    throw std::invalid_argument("unknown structure: " + name);
}

static long long current_rss_kb() {
#ifdef __linux__
    std::ifstream in("/proc/self/status");
    std::string key;
    while (in >> key) {
        if (key == "VmRSS:") { long long value = 0; std::string unit; in >> value >> unit; return value; }
        std::string rest; std::getline(in, rest);
    }
#endif
    return -1;
}

static double time_queries(Index& index, const std::vector<Query>& queries, char type, int rounds) {
    std::vector<std::string> selected;
    for (const auto& q : queries) if (q.type == type) selected.push_back(q.value);
    if (selected.empty()) return 0.0;
    volatile std::size_t sink = 0;
    std::vector<double> samples;
    for (int r = 0; r < rounds + 1; ++r) {
        const auto start = Clock::now();
        for (const auto& q : selected) {
            if (type == 'S' || type == 'M' || type == 'B') sink += index.contains(q) ? 1 : 0;
            else if (type == 'P') sink += index.prefix_exists(q) ? 1 : 0;
            else if (type == 'E') sink += index.enumerate(q).size();
            else if (type == 'L') sink += index.longest_prefix_match(q).size();
        }
        const auto stop = Clock::now();
        if (r > 0) {
            const double ns = std::chrono::duration<double, std::nano>(stop - start).count();
            samples.push_back(ns / static_cast<double>(selected.size()));
        }
    }
    (void)sink;
    return summarize(samples).median;
}

static OperationStats count_queries(Index& index, const std::vector<Query>& queries, char type) {
    index.reset_stats();
    index.set_instrumentation(true);
    for (const auto& q : queries) if (q.type == type) {
        if (type == 'S' || type == 'M' || type == 'B') (void)index.contains(q.value);
        else if (type == 'P') (void)index.prefix_exists(q.value);
        else if (type == 'E') (void)index.enumerate(q.value);
        else if (type == 'L') (void)index.longest_prefix_match(q.value);
    }
    const auto result = index.stats();
    index.set_instrumentation(false);
    return result;
}

static void validate_against_oracle(Index& index, const std::vector<WeightedKey>& items,
                                    const std::vector<Query>& queries) {
    std::map<std::string, std::int64_t> oracle;
    for (const auto& item : items) oracle[item.first] = item.second;
    if (index.size() != oracle.size()) throw std::runtime_error("key-count mismatch after build");
    for (const auto& item : items)
        if (!index.contains(item.first)) throw std::runtime_error("missing inserted key: " + item.first);
    for (const auto& q : queries) {
        if (q.type == 'S' || q.type == 'M' || q.type == 'B') {
            const bool expected = oracle.find(q.value) != oracle.end();
            if (index.contains(q.value) != expected) throw std::runtime_error("exact lookup mismatch: " + q.value);
        } else if (q.type == 'P') {
            auto it = oracle.lower_bound(q.value);
            const bool expected = it != oracle.end() && starts_with(it->first, q.value);
            if (index.prefix_exists(q.value) != expected) throw std::runtime_error("prefix mismatch: " + q.value);
        } else if (q.type == 'E') {
            std::vector<std::string> expected;
            for (auto it = oracle.lower_bound(q.value); it != oracle.end() && starts_with(it->first, q.value); ++it)
                expected.push_back(it->first);
            if (index.enumerate(q.value) != expected) throw std::runtime_error("enumeration mismatch: " + q.value);
        } else if (q.type == 'L') {
            std::string expected;
            for (std::size_t i = 1; i <= q.value.size(); ++i) {
                const auto candidate = q.value.substr(0, i);
                if (oracle.find(candidate) != oracle.end()) expected = candidate;
            }
            if (index.longest_prefix_match(q.value) != expected) throw std::runtime_error("longest-prefix mismatch: " + q.value);
        }
    }
}

BenchRow run_one(const DatasetCase& d, const std::string& structure, int repeats) {
    BenchRow row;
    row.dataset = d.id; row.structure = structure; row.distribution = d.distribution;
    row.n = d.items.size();
    for (const auto& item : d.items) row.total_chars += decode_utf8(item.first).size();

    std::vector<double> build_samples;
    for (int r = 0; r < repeats + 1; ++r) {
        auto index = make_index(structure);
        const auto start = Clock::now();
        for (const auto& item : d.items) index->insert(item.first, item.second);
        const auto stop = Clock::now();
        if (r > 0) build_samples.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
        if (index->size() != d.items.size()) throw std::runtime_error("build size check failed for " + d.id);
    }
    const auto build_summary = summarize(build_samples);
    row.build_median_ms = build_summary.median;
    row.build_mean_ms = build_summary.mean;
    row.build_sd_ms = build_summary.sd;
    row.build_iqr_ms = build_summary.iqr;
    row.insert_avg_ns = row.build_median_ms * 1e6 / static_cast<double>(row.n);

    const long long rss_before = current_rss_kb();
    auto index = make_index(structure);
    for (const auto& item : d.items) index->insert(item.first, item.second);
    const long long rss_after = current_rss_kb();
    validate_against_oracle(*index, d.items, d.queries);
    row.rss_delta_kb = (rss_before >= 0 && rss_after >= 0) ? rss_after - rss_before : -1;

    row.exact_hit_avg_ns = time_queries(*index, d.queries, 'S', repeats);
    row.exact_miss_avg_ns = time_queries(*index, d.queries, 'M', repeats);
    row.exact_first_miss_avg_ns = time_queries(*index, d.queries, 'B', repeats);
    row.prefix_loc_avg_ns = time_queries(*index, d.queries, 'P', repeats);
    row.enumeration_avg_ns = time_queries(*index, d.queries, 'E', repeats);
    row.longest_prefix_avg_ns = time_queries(*index, d.queries, 'L', repeats);

    row.hit_stats = count_queries(*index, d.queries, 'S');
    row.miss_stats = count_queries(*index, d.queries, 'M');
    row.first_miss_stats = count_queries(*index, d.queries, 'B');
    row.prefix_stats = count_queries(*index, d.queries, 'P');
    row.enumeration_stats = count_queries(*index, d.queries, 'E');
    row.longest_stats = count_queries(*index, d.queries, 'L');

    // Delete timing excludes instrumentation and index construction. A separate
    // instrumented pass records structural work without contaminating latency.
    const std::size_t delete_count = std::max<std::size_t>(1, std::min<std::size_t>(d.items.size() / 10, 1000));
    std::vector<double> delete_samples;
    for (int r = 0; r < repeats + 1; ++r) {
        auto copy = make_index(structure);
        for (const auto& item : d.items) copy->insert(item.first, item.second);
        const auto start = Clock::now();
        for (std::size_t i = 0; i < delete_count; ++i) (void)copy->erase(d.items[i].first);
        const auto stop = Clock::now();
        if (r > 0) {
            const double ns = std::chrono::duration<double, std::nano>(stop - start).count();
            delete_samples.push_back(ns / static_cast<double>(delete_count));
        }
    }
    row.delete_avg_ns = summarize(delete_samples).median;
    auto delete_counted = make_index(structure);
    for (const auto& item : d.items) delete_counted->insert(item.first, item.second);
    delete_counted->reset_stats(); delete_counted->set_instrumentation(true);
    for (std::size_t i = 0; i < delete_count; ++i) (void)delete_counted->erase(d.items[i].first);
    row.delete_stats = delete_counted->stats();
    delete_counted->set_instrumentation(false);

    auto counted = make_index(structure);
    counted->reset_stats(); counted->set_instrumentation(true);
    for (const auto& item : d.items) counted->insert(item.first, item.second);
    row.build_stats = counted->stats();
    counted->set_instrumentation(false);

    row.node_count = index->node_count();
    row.label_char_count = index->label_char_count();
    row.estimated_bytes = index->estimated_bytes();
    return row;
}

void write_benchmark_csv(const fs::path& path, const std::vector<BenchRow>& rows) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write benchmark CSV");
    out << "dataset,structure,distribution,n,total_chars,build_median_ms,build_mean_ms,build_sd_ms,build_iqr_ms,insert_avg_ns,exact_hit_avg_ns,exact_miss_avg_ns,exact_first_miss_avg_ns,prefix_loc_avg_ns,enumeration_avg_ns,longest_prefix_avg_ns,delete_avg_ns,node_count,label_char_count,estimated_bytes,rss_delta_kb,build_char_comparisons,build_node_visits,build_child_lookups,build_edge_splits,exact_hit_char_comparisons,exact_hit_node_visits,exact_miss_char_comparisons,exact_miss_node_visits,first_miss_char_comparisons,first_miss_node_visits,prefix_char_comparisons,prefix_node_visits,enumeration_char_comparisons,enumeration_node_visits,enumeration_output_keys,longest_prefix_char_comparisons,longest_prefix_node_visits,delete_char_comparisons,delete_node_visits,delete_edge_merges,build_sibling_inspections,hit_sibling_inspections,miss_sibling_inspections,first_miss_sibling_inspections,prefix_sibling_inspections,enumeration_sibling_inspections,longest_sibling_inspections,delete_sibling_inspections\n";
    for (const auto& r : rows) {
        out << csv_quote(r.dataset) << ',' << csv_quote(r.structure) << ',' << csv_quote(r.distribution) << ','
            << r.n << ',' << r.total_chars << ',' << csv_number(r.build_median_ms, 6) << ','
            << csv_number(r.build_mean_ms, 6) << ',' << csv_number(r.build_sd_ms, 6) << ',' << csv_number(r.build_iqr_ms, 6) << ','
            << csv_number(r.insert_avg_ns, 3) << ',' << csv_number(r.exact_hit_avg_ns, 3) << ','
            << csv_number(r.exact_miss_avg_ns, 3) << ',' << csv_number(r.exact_first_miss_avg_ns, 3) << ','
            << csv_number(r.prefix_loc_avg_ns, 3) << ',' << csv_number(r.enumeration_avg_ns, 3) << ','
            << csv_number(r.longest_prefix_avg_ns, 3) << ',' << csv_number(r.delete_avg_ns, 3) << ','
            << r.node_count << ',' << r.label_char_count << ',' << r.estimated_bytes << ',' << r.rss_delta_kb << ','
            << r.build_stats.character_comparisons << ',' << r.build_stats.node_visits << ',' << r.build_stats.child_lookups << ',' << r.build_stats.edge_splits << ','
            << r.hit_stats.character_comparisons << ',' << r.hit_stats.node_visits << ','
            << r.miss_stats.character_comparisons << ',' << r.miss_stats.node_visits << ','
            << r.first_miss_stats.character_comparisons << ',' << r.first_miss_stats.node_visits << ','
            << r.prefix_stats.character_comparisons << ',' << r.prefix_stats.node_visits << ','
            << r.enumeration_stats.character_comparisons << ',' << r.enumeration_stats.node_visits << ',' << r.enumeration_stats.emitted_keys << ','
            << r.longest_stats.character_comparisons << ',' << r.longest_stats.node_visits << ','
            << r.delete_stats.character_comparisons << ',' << r.delete_stats.node_visits << ',' << r.delete_stats.edge_merges << ',' << r.build_stats.sibling_inspections << ',' << r.hit_stats.sibling_inspections << ',' << r.miss_stats.sibling_inspections << ',' << r.first_miss_stats.sibling_inspections << ',' << r.prefix_stats.sibling_inspections << ',' << r.enumeration_stats.sibling_inspections << ',' << r.longest_stats.sibling_inspections << ',' << r.delete_stats.sibling_inspections << '\n';
    }
}

} // namespace ta6404::experiment
