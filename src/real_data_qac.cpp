#include "real_data_internal.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace ta6404::real_data {

using Clock = std::chrono::steady_clock;

Result evaluate_qac(const std::string& structure, const std::vector<WeightedKey>& items,
                    const std::vector<PairRow>& pairs, std::size_t source_rows,
                    int repeats) {
    Result r;
    r.dataset = "AOL_SIGIR2017_QAC";
    r.structure = structure;
    r.source_rows = source_rows;
    r.keys = items.size();
    r.queries = pairs.size();
    std::set<std::string> unique_prefix_set;
    for (const auto& p : pairs) unique_prefix_set.insert(p.prefix);
    r.unique_prefixes = unique_prefix_set.size();

    std::vector<double> build_samples;
    std::unique_ptr<Index> index;
    for (int round = 0; round < repeats + 1; ++round) {
        auto candidate = make_index(structure);
        const auto start = Clock::now();
        for (const auto& item : items) candidate->insert(item.first, item.second);
        const auto stop = Clock::now();
        if (round > 0) build_samples.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
        if (round == repeats) index = std::move(candidate);
    }
    r.build_ms = median(build_samples);
    r.nodes = index->node_count();
    r.bytes = index->estimated_bytes();
    for (const auto& item : items) r.chars += decode_utf8(item.first).size();

    std::map<std::string, std::vector<WeightedKey>> suggestions;
    std::vector<std::string> unique_prefixes(unique_prefix_set.begin(), unique_prefix_set.end());
    for (const auto& prefix : unique_prefixes)
        if (index->prefix_exists(prefix)) ++r.prefix_hits;
    r.prefix_coverage = unique_prefixes.empty() ? 0.0 : static_cast<double>(r.prefix_hits) / unique_prefixes.size();

    // Count only Top-10 enumeration work; keep prefix-existence checks separate.
    index->reset_stats(); index->set_instrumentation(true);
    for (const auto& prefix : unique_prefixes) {
        auto candidates = index->top_k(prefix, 10);
        for (unsigned char c : prefix) { r.candidate_digest ^= c; r.candidate_digest *= 1099511628211ULL; }
        for (const auto& candidate : candidates) {
            const std::string payload = candidate.first + "\t" + std::to_string(candidate.second);
            for (unsigned char c : payload) { r.candidate_digest ^= c; r.candidate_digest *= 1099511628211ULL; }
            r.candidate_digest ^= 0xFFU; r.candidate_digest *= 1099511628211ULL;
        }
        suggestions.emplace(prefix, std::move(candidates));
    }
    r.node_visits = index->stats().node_visits;
    r.char_comparisons = index->stats().character_comparisons;
    index->set_instrumentation(false);

    double reciprocal_sum = 0, covered_reciprocal_sum = 0;
    std::size_t hit1 = 0, hit5 = 0, hit10 = 0;
    for (const auto& pair : pairs) {
        const bool target_present = index->contains(pair.target);
        if (target_present) ++r.covered;
        const auto& candidates = suggestions.at(pair.prefix);
        std::size_t rank = 0;
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].first == pair.target) { rank = i + 1; break; }
        }
        if (rank == 1) ++hit1;
        if (rank >= 1 && rank <= 5) ++hit5;
        if (rank >= 1 && rank <= 10) ++hit10;
        if (rank >= 1) {
            const double rr = 1.0 / static_cast<double>(rank);
            reciprocal_sum += rr;
            covered_reciprocal_sum += rr;
        }
    }
    const double denom = pairs.empty() ? 1.0 : static_cast<double>(pairs.size());
    r.target_coverage = static_cast<double>(r.covered) / denom;
    r.hit1 = static_cast<double>(hit1) / denom;
    r.hit5 = static_cast<double>(hit5) / denom;
    r.hit10 = static_cast<double>(hit10) / denom;
    r.mrr = reciprocal_sum / denom;
    r.covered_mrr = r.covered ? covered_reciprocal_sum / static_cast<double>(r.covered) : 0.0;

    // Benchmark top-10 lookup on at most 1,000 sorted unique prefixes.
    const std::size_t timed_count = std::min<std::size_t>(1000, unique_prefixes.size());
    std::vector<std::size_t> timed_indices;
    timed_indices.reserve(timed_count);
    for (std::size_t i = 0; i < timed_count; ++i)
        timed_indices.push_back((i * unique_prefixes.size()) / timed_count);
    std::vector<double> topk_samples, prefix_samples;
    volatile std::size_t sink = 0;
    for (int round = 0; round < repeats + 1; ++round) {
        auto start = Clock::now();
        for (std::size_t idx : timed_indices) sink += index->top_k(unique_prefixes[idx], 10).size();
        auto stop = Clock::now();
        if (round > 0 && timed_count)
            topk_samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count() / timed_count);
        start = Clock::now();
        for (std::size_t idx : timed_indices) sink += index->prefix_exists(unique_prefixes[idx]) ? 1 : 0;
        stop = Clock::now();
        if (round > 0 && timed_count)
            prefix_samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count() / timed_count);
    }
    (void)sink;
    r.top10_us = median(topk_samples);
    r.prefix_us = median(prefix_samples);
    return r;
}

void write_qac_results(const fs::path& root, const std::vector<Result>& results,
                       std::size_t selected_rows, std::size_t malformed_pairs) {
    fs::create_directories(root / "results");
    std::ofstream out(root / "results" / "real_qac_summary.csv");
    if (!out) throw std::runtime_error("cannot write real_qac_summary.csv");
    out << "dataset,structure,background_rows,sampled_background_rows,sampling_modulus,sampling_method,unique_keys,total_key_chars,test_pairs,unique_prefixes,malformed_test_rows,covered_targets,target_coverage,prefix_coverage,hit_at_1,hit_at_5,hit_at_10,mrr_all,mrr_covered_at_10,build_median_ms,top10_avg_us,prefix_lookup_avg_us,node_count,estimated_bytes,top10_node_visits,top10_char_comparisons\n";
    for (const auto& r : results) {
        out << r.dataset << ',' << r.structure << ',' << r.source_rows << ',' << selected_rows << ','
            << r.sample_modulus << ",fnv1a_modulo," << r.keys << ',' << r.chars << ','
            << r.queries << ',' << r.unique_prefixes << ',' << malformed_pairs << ',' << r.covered << ','
            << std::fixed << std::setprecision(6)
            << r.target_coverage << ',' << r.prefix_coverage << ',' << r.hit1 << ',' << r.hit5 << ','
            << r.hit10 << ',' << r.mrr << ',' << r.covered_mrr << ',' << r.build_ms << ','
            << r.top10_us << ',' << r.prefix_us << ',' << r.nodes << ',' << r.bytes << ','
            << r.node_visits << ',' << r.char_comparisons << '\n';
    }
}

} // namespace ta6404::real_data
