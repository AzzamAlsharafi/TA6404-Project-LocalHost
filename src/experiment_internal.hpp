#ifndef TA6404_EXPERIMENT_INTERNAL_HPP
#define TA6404_EXPERIMENT_INTERNAL_HPP

#include "common.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace ta6404::experiment {

namespace fs = std::filesystem;

struct Query {
    char type{};
    std::string value;
};

struct DatasetCase {
    std::string id;
    std::string distribution;
    std::string description;
    std::uint64_t seed{};
    std::uint64_t query_seed{};
    std::vector<WeightedKey> items;
    std::vector<Query> queries;
};

struct SummaryStats {
    double median = 0;
    double mean = 0;
    double sd = 0;
    double iqr = 0;
    double minimum = 0;
    double maximum = 0;
};

struct BenchRow {
    std::string dataset, structure, distribution;
    std::size_t n = 0, total_chars = 0;
    double build_median_ms = 0, build_mean_ms = 0, build_sd_ms = 0, build_iqr_ms = 0;
    double insert_avg_ns = 0, exact_hit_avg_ns = 0, exact_miss_avg_ns = 0;
    double exact_first_miss_avg_ns = 0, prefix_loc_avg_ns = 0, enumeration_avg_ns = 0;
    double longest_prefix_avg_ns = 0, delete_avg_ns = 0;
    std::size_t node_count = 0, label_char_count = 0, estimated_bytes = 0;
    long long rss_delta_kb = -1;
    OperationStats build_stats, hit_stats, miss_stats, first_miss_stats;
    OperationStats prefix_stats, enumeration_stats, longest_stats, delete_stats;
};

struct OlsFit {
    bool valid = false;
    double slope = 0, intercept = 0, r2 = 0, slope_se = 0;
    double ci_low = 0, ci_high = 0;
    int df = 0, points = 0;
    std::string verdict = "untrusted_fit", reason;
};

bool starts_with(const std::string& value, const std::string& prefix);
std::vector<WeightedKey> make_random_average(std::size_t n, std::uint64_t seed);
std::vector<WeightedKey> make_shared_stem(std::size_t n, std::uint64_t seed);
std::vector<WeightedKey> make_nested_prefix(std::size_t n);
std::vector<DatasetCase> build_matrix(std::uint64_t base_seed);
std::vector<DatasetCase> load_matrix(const fs::path& results);
void write_dataset_files(const fs::path& root, const std::vector<DatasetCase>& cases);
std::vector<WeightedKey> read_items(const fs::path& path);
std::vector<Query> read_queries(const fs::path& path);

std::unique_ptr<Index> make_index(const std::string& name);
SummaryStats summarize(std::vector<double> values);
std::string csv_quote(const std::string& value);
std::string csv_number(double value, int precision = 6);
BenchRow run_one(const DatasetCase& data, const std::string& structure, int repeats);
void write_benchmark_csv(const fs::path& path, const std::vector<BenchRow>& rows);

OlsFit fit_log_log(const std::vector<double>& xs, const std::vector<double>& ys,
                   const std::optional<double>& expected_slope);
void write_comparison_summary(const fs::path& root, const std::vector<BenchRow>& rows);
void write_scaling_analysis(const fs::path& root, const std::vector<BenchRow>& rows);
std::vector<BenchRow> read_benchmark_csv(const fs::path& path);
void validate_paired_results(const std::vector<BenchRow>& rows);

} // namespace ta6404::experiment
#endif
