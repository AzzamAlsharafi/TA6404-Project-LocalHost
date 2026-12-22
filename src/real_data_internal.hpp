#ifndef TA6404_REAL_DATA_INTERNAL_HPP
#define TA6404_REAL_DATA_INTERNAL_HPP

#include "common.hpp"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace ta6404::real_data {

namespace fs = std::filesystem;

struct PairRow {
    std::string prefix;
    std::string target;
};

struct Result {
    std::string dataset, structure;
    std::size_t source_rows = 0, sampled_rows = 0, sample_modulus = 0;
    std::size_t keys = 0, chars = 0, queries = 0, unique_prefixes = 0;
    std::size_t covered = 0, prefix_hits = 0;
    double prefix_coverage = 0, target_coverage = 0;
    double hit1 = 0, hit5 = 0, hit10 = 0, mrr = 0, covered_mrr = 0;
    double build_ms = 0, top10_us = 0, prefix_us = 0;
    std::size_t nodes = 0, bytes = 0;
    std::uint64_t node_visits = 0, char_comparisons = 0;
    std::uint64_t candidate_digest = 14695981039346656037ULL;
};

std::string lower_ascii(std::string value);
std::string strip_cr(std::string value);
bool starts_with(const std::string& value, const std::string& prefix);
std::uint64_t fnv1a(const std::string& value);
double median(std::vector<double> values);
std::unique_ptr<Index> make_index(const std::string& name);
std::int64_t parse_positive_weight(const std::string& value, bool& ok);
std::vector<WeightedKey> load_background(const fs::path& path, std::size_t modulus,
                                          std::size_t& source_rows, std::size_t& selected_rows);
std::vector<PairRow> load_pairs(const fs::path& path, std::size_t& malformed);
Result evaluate_qac(const std::string& structure, const std::vector<WeightedKey>& items,
                    const std::vector<PairRow>& pairs, std::size_t source_rows, int repeats);
void write_qac_results(const fs::path& root, const std::vector<Result>& results,
                        std::size_t selected_rows, std::size_t malformed_pairs);
std::vector<WeightedKey> load_wordlist(const fs::path& path, std::size_t& source_rows);
void run_wordlist(const fs::path& root, const fs::path& input, int repeats);
int self_test();

} // namespace ta6404::real_data
#endif
