#include "real_data_internal.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <vector>

namespace ta6404::real_data {

using Clock = std::chrono::steady_clock;

void run_wordlist(const fs::path& root, const fs::path& input, int repeats) {
    const std::string dataset = input.extension() == ".dic" ? "Hunspell-en_US" : "SCOWL";
    std::size_t source_rows = 0;
    const auto items = load_wordlist(input, source_rows);
    if (items.empty()) throw std::runtime_error("wordlist contains no usable words");
    std::set<std::string> prefixes;
    for (const auto& item : items) {
        const auto symbols = decode_utf8(item.first);
        const std::size_t n = symbols.size();
        for (std::size_t len : {std::size_t(1), std::size_t(2), std::size_t(3), n > 1 ? n - 1 : n}) {
            if (len > 0 && len <= n) prefixes.insert(encode_utf8(std::u32string_view(symbols).substr(0, len)));
        }
    }
    std::vector<std::string> queries(prefixes.begin(), prefixes.end());
    std::ofstream out(root / "results" / "real_wordlist_summary.csv");
    if (!out) throw std::runtime_error("cannot write real_wordlist_summary.csv");
    out << "dataset,structure,source_rows,unique_words,total_symbols,unique_prefixes,build_median_ms,prefix_lookup_avg_us,node_count,estimated_bytes,prefix_sibling_inspections\n";
    for (const std::string structure : {"trie", "radix"}) {
        std::vector<double> build_samples, lookup_samples;
        std::unique_ptr<Index> index;
        for (int round = 0; round < repeats + 1; ++round) {
            auto candidate = make_index(structure);
            const auto start = Clock::now();
            for (const auto& item : items) candidate->insert(item.first, item.second);
            const auto stop = Clock::now();
            if (round > 0) build_samples.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
            if (round == repeats) index = std::move(candidate);
        }
        volatile std::size_t sink = 0;
        for (int round = 0; round < repeats + 1; ++round) {
            const auto start = Clock::now();
            for (const auto& prefix : queries) sink += index->prefix_exists(prefix) ? 1 : 0;
            const auto stop = Clock::now();
            if (round > 0 && !queries.empty())
                lookup_samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count() / queries.size());
        }
        (void)sink;
        for (const auto& item : items)
            if (!index->contains(item.first)) throw std::runtime_error("wordlist exact lookup mismatch");
        index->reset_stats(); index->set_instrumentation(true);
        for (const auto& prefix : queries)
            if (!index->prefix_exists(prefix)) throw std::runtime_error("wordlist prefix mismatch");
        const auto sibling_work = index->stats().sibling_inspections;
        index->set_instrumentation(false);
        std::size_t chars = 0;
        for (const auto& item : items) chars += decode_utf8(item.first).size();
        out << dataset << ',' << structure << ',' << source_rows << ',' << items.size() << ',' << chars << ','
            << queries.size() << ',' << std::fixed << std::setprecision(6) << median(build_samples) << ','
            << median(lookup_samples) << ',' << index->node_count() << ',' << index->estimated_bytes() << ',' << sibling_work << '\n';
    }
    std::cout << dataset << " wordlist: source_rows=" << source_rows << " unique_words=" << items.size()
              << " unique_prefixes=" << queries.size() << '\n';
}

} // namespace ta6404::real_data
