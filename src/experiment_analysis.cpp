#include "experiment_internal.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <sstream>
#include <utility>

namespace ta6404::experiment {

static double median_of(std::vector<double> values) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const std::size_t m = values.size() / 2;
    return values.size() % 2 ? values[m] : (values[m - 1] + values[m]) / 2.0;
}

static double quantile_discrete(const std::vector<double>& sorted, double q) {
    if (sorted.empty()) return 0.0;
    const auto idx = static_cast<std::size_t>(std::floor(q * static_cast<double>(sorted.size() - 1)));
    return sorted[std::min(idx, sorted.size() - 1)];
}

SummaryStats summarize(std::vector<double> values) {
    SummaryStats s;
    if (values.empty()) return s;
    std::sort(values.begin(), values.end());
    s.minimum = values.front();
    s.maximum = values.back();
    s.median = median_of(values);
    s.mean = std::accumulate(values.begin(), values.end(), 0.0) / values.size();
    if (values.size() > 1) {
        double ss = 0;
        for (double v : values) ss += (v - s.mean) * (v - s.mean);
        s.sd = std::sqrt(ss / static_cast<double>(values.size() - 1));
    }
    s.iqr = quantile_discrete(values, 0.75) - quantile_discrete(values, 0.25);
    return s;
}

std::string csv_quote(const std::string& value) {
    if (value.find_first_of(",\"\n\r") == std::string::npos) return value;
    std::string out = "\"";
    for (char c : value) { if (c == '"') out += "\"\""; else out += c; }
    return out + "\"";
}

std::string csv_number(double value, int precision) {
    if (!std::isfinite(value)) return "";
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << value;
    return out.str();
}

void write_comparison_summary(const fs::path& root, const std::vector<BenchRow>& rows) {
    std::map<std::string, std::map<std::string, const BenchRow*>> groups;
    for (const auto& r : rows) groups[r.dataset][r.structure] = &r;
    std::ofstream out(root / "results" / "comparison_summary.csv");
    if (!out) throw std::runtime_error("cannot write comparison summary");
    out << "dataset,distribution,n,trie_nodes,radix_nodes,node_reduction_pct,trie_estimated_bytes,radix_estimated_bytes,memory_reduction_pct,trie_build_ms,radix_build_ms,trie_exact_hit_ns,radix_exact_hit_ns,trie_first_miss_ns,radix_first_miss_ns,trie_prefix_ns,radix_prefix_ns,trie_enumeration_ns,radix_enumeration_ns\n";
    for (const auto& group : groups) {
        if (!group.second.count("trie") || !group.second.count("radix")) continue;
        const auto& t = *group.second.at("trie"); const auto& r = *group.second.at("radix");
        const double node_reduction = t.node_count ? (1.0 - static_cast<double>(r.node_count) / t.node_count) * 100.0 : 0.0;
        const double mem_reduction = t.estimated_bytes ? (1.0 - static_cast<double>(r.estimated_bytes) / t.estimated_bytes) * 100.0 : 0.0;
        out << csv_quote(t.dataset) << ',' << csv_quote(t.distribution) << ',' << t.n << ','
            << t.node_count << ',' << r.node_count << ',' << csv_number(node_reduction, 3) << ','
            << t.estimated_bytes << ',' << r.estimated_bytes << ',' << csv_number(mem_reduction, 3) << ','
            << csv_number(t.build_median_ms, 6) << ',' << csv_number(r.build_median_ms, 6) << ','
            << csv_number(t.exact_hit_avg_ns, 3) << ',' << csv_number(r.exact_hit_avg_ns, 3) << ','
            << csv_number(t.exact_first_miss_avg_ns, 3) << ',' << csv_number(r.exact_first_miss_avg_ns, 3) << ','
            << csv_number(t.prefix_loc_avg_ns, 3) << ',' << csv_number(r.prefix_loc_avg_ns, 3) << ','
            << csv_number(t.enumeration_avg_ns, 3) << ',' << csv_number(r.enumeration_avg_ns, 3) << '\n';
    }
}

static double t_critical_95(int df) {
    static const std::array<double, 25> values{{12.706,4.303,3.182,2.776,2.571,2.447,2.365,2.306,2.262,2.228,2.215,2.179,2.160,2.145,2.131,2.120,2.110,2.101,2.093,2.086,2.080,2.074,2.069,2.064,2.060}};
    if (df < 1) throw std::invalid_argument("t critical df must be positive");
    return values[static_cast<std::size_t>(std::min(df, 25) - 1)];
}

OlsFit fit_log_log(const std::vector<double>& xs, const std::vector<double>& ys,
                          const std::optional<double>& theory) {
    OlsFit fit;
    if (xs.size() != ys.size() || xs.size() < 4) {
        fit.reason = "fewer than four usable scale points; no reliable fit";
        return fit;
    }
    std::vector<double> x, y;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (xs[i] <= 0 || ys[i] <= 0) {
            fit.reason = "non-positive scale or measured cost cannot be log-transformed";
            return fit;
        }
        x.push_back(std::log(xs[i])); y.push_back(std::log(ys[i]));
    }
    const double mx = std::accumulate(x.begin(), x.end(), 0.0) / x.size();
    const double my = std::accumulate(y.begin(), y.end(), 0.0) / y.size();
    double sxx = 0, sxy = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        sxx += (x[i] - mx) * (x[i] - mx);
        sxy += (x[i] - mx) * (y[i] - my);
    }
    if (sxx <= std::numeric_limits<double>::epsilon()) {
        fit.reason = "degenerate scale values";
        return fit;
    }
    fit.slope = sxy / sxx;
    fit.intercept = my - fit.slope * mx;
    double ss_res = 0, ss_tot = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double residual = y[i] - (fit.intercept + fit.slope * x[i]);
        ss_res += residual * residual;
        ss_tot += (y[i] - my) * (y[i] - my);
    }
    fit.r2 = ss_tot > 0 ? 1.0 - ss_res / ss_tot : 1.0;
    fit.r2 = std::max(0.0, std::min(1.0, fit.r2));
    fit.df = static_cast<int>(x.size()) - 2;
    fit.points = static_cast<int>(x.size());
    const double variance = fit.df > 0 ? ss_res / fit.df : 0.0;
    fit.slope_se = variance > 0 ? std::sqrt(variance / sxx) : 0.0;
    const double margin = t_critical_95(fit.df) * fit.slope_se;
    fit.ci_low = fit.slope - margin;
    fit.ci_high = fit.slope + margin;
    fit.valid = true;

    if (fit.r2 < 0.98) {
        fit.verdict = "untrusted_fit";
        fit.reason = "R-squared is below 0.98; measurement noise dominates the fitted trend";
    } else if (!theory.has_value()) {
        fit.verdict = "inconclusive";
        fit.reason = "no theoretical exponent was specified for this measurement";
    } else if (fit.ci_low <= *theory && *theory <= fit.ci_high) {
        fit.verdict = "consistent";
        fit.reason = "the theoretical exponent lies inside the 95% confidence interval";
    } else if ((fit.ci_high - fit.ci_low) > 0.3) {
        fit.verdict = "inconclusive";
        fit.reason = "the 95% confidence interval is too wide to distinguish the theoretical exponent";
    } else {
        fit.verdict = "inconsistent";
        fit.reason = "the theoretical exponent lies outside the 95% confidence interval; discuss the discrepancy";
    }
    return fit;
}

void write_scaling_analysis(const fs::path& root, const std::vector<BenchRow>& rows) {
    std::ofstream out(root / "results" / "scaling_analysis.csv");
    if (!out) throw std::runtime_error("cannot write scaling analysis");
    out << "family,structure,metric,x_variable,alpha,intercept,ci95_low,ci95_high,r_squared,slope_stderr,theory,verdict,reason,n_points\n";
    auto emit = [&](const std::string& family, const std::string& structure, const std::string& metric,
                    const std::string& xvar, const std::vector<double>& xs, const std::vector<double>& ys,
                    std::optional<double> theory) {
        const OlsFit f = fit_log_log(xs, ys, theory);
        out << csv_quote(family) << ',' << csv_quote(structure) << ',' << csv_quote(metric) << ',' << csv_quote(xvar) << ',';
        if (f.valid) out << csv_number(f.slope, 6) << ',' << csv_number(f.intercept, 6) << ','
                         << csv_number(f.ci_low, 6) << ',' << csv_number(f.ci_high, 6) << ','
                         << csv_number(f.r2, 6) << ',' << csv_number(f.slope_se, 6) << ',';
        else out << ",,,,,";
        if (theory.has_value()) out << csv_number(*theory, 3);
        out << ',' << csv_quote(f.verdict) << ',' << csv_quote(f.reason) << ',' << f.points << '\n';
    };

    for (const std::string family : {"random-average", "shared-stem-high-compression"}) {
        std::vector<const BenchRow*> selected;
        for (const auto& r : rows) if (r.distribution == family) selected.push_back(&r);
        for (const std::string structure : {"trie", "radix"}) {
            std::vector<double> xs, build, nodes, bytes;
            std::sort(selected.begin(), selected.end(), [](auto a, auto b) { return a->n < b->n; });
            for (const auto* r : selected) if (r->structure == structure) {
                xs.push_back(static_cast<double>(r->n));
                build.push_back(r->build_median_ms);
                nodes.push_back(static_cast<double>(r->node_count));
                bytes.push_back(static_cast<double>(r->estimated_bytes));
            }
            std::vector<double> total_chars;
            for (const auto* r : selected) if (r->structure == structure) total_chars.push_back(static_cast<double>(r->total_chars));
            emit(family, structure, "build_median_ms", "total_chars", total_chars, build, 1.0);
            emit(family, structure, "node_count", "n", xs, nodes, structure == "radix" ? std::optional<double>(1.0) : std::nullopt);
            emit(family, structure, "estimated_bytes", "n", xs, bytes, std::nullopt);
        }
    }

    std::vector<const BenchRow*> mrows;
    for (const auto& r : rows) if (r.distribution == "query-length-sweep") mrows.push_back(&r);
    std::sort(mrows.begin(), mrows.end(), [](auto a, auto b) { return a->n < b->n; });
    for (const std::string structure : {"trie", "radix"}) {
        std::vector<double> ms, comparisons, visits, hit_siblings, best_siblings, worst_siblings;
        for (const auto* r : mrows) if (r->structure == structure) {
            ms.push_back(static_cast<double>(std::stoull(r->dataset.substr(2))));
            comparisons.push_back(static_cast<double>(r->hit_stats.character_comparisons));
            visits.push_back(static_cast<double>(r->hit_stats.node_visits));
            hit_siblings.push_back(static_cast<double>(r->hit_stats.sibling_inspections));
            best_siblings.push_back(static_cast<double>(r->first_miss_stats.sibling_inspections));
            worst_siblings.push_back(static_cast<double>(r->miss_stats.sibling_inspections));
        }
        emit("query-length-sweep", structure, "average_case_exact_hit_char_comparisons", "m", ms, comparisons, 1.0);
        emit("query-length-sweep", structure, "average_case_exact_hit_node_visits", "m", ms, visits,
             structure == "trie" ? std::optional<double>(1.0) : std::optional<double>(0.0));

        emit("query-length-sweep", structure, "average_hit_sibling_inspections", "m", ms, hit_siblings,
             structure == "trie" ? 1.0 : 0.0);
        emit("query-length-sweep", structure, "best_miss_sibling_inspections", "m", ms, best_siblings, 0.0);
        emit("query-length-sweep", structure, "late_miss_sibling_inspections", "m", ms, worst_siblings,
             structure == "trie" ? 1.0 : 0.0);
        std::vector<double> best_time, best_visits;
        std::vector<double> average_time;
        std::vector<double> worst_time, worst_comparisons, worst_visits;
        std::vector<double> worst_work_scale;
        for (const auto* r : mrows) if (r->structure == structure) {
            best_time.push_back(r->exact_first_miss_avg_ns);
            best_visits.push_back(static_cast<double>(r->first_miss_stats.node_visits));
            average_time.push_back(r->exact_hit_avg_ns);
            worst_time.push_back(r->exact_miss_avg_ns);
            worst_comparisons.push_back(static_cast<double>(r->miss_stats.character_comparisons));
            worst_visits.push_back(static_cast<double>(r->miss_stats.node_visits));
            // Both Standard Trie and Radix Tree attempt the m matched symbols
            // plus the appended mismatch symbol (m+1 total symbol attempts).
            worst_work_scale.push_back(static_cast<double>(
                std::stoull(r->dataset.substr(2)) + 1));
        }
        emit("query-length-sweep", structure, "best_case_first_symbol_miss_time_ns", "m", ms, best_time, std::nullopt);
        emit("query-length-sweep", structure, "best_case_first_symbol_miss_node_visits", "m", ms, best_visits, 0.0);
        emit("query-length-sweep", structure, "average_case_successful_lookup_time_ns", "m", ms, average_time, 1.0);
        emit("query-length-sweep", structure, "worst_case_late_mismatch_time_ns", "m", ms, worst_time, 1.0);
        emit("query-length-sweep", structure, "worst_case_late_mismatch_char_comparisons",
             "m+1", worst_work_scale, worst_comparisons, 1.0);
        emit("query-length-sweep", structure, "worst_case_late_mismatch_node_visits",
             "m+1", worst_work_scale, worst_visits,
             structure == "trie" ? std::optional<double>(1.0) : std::optional<double>(0.0));
    }
}

std::vector<BenchRow> read_benchmark_csv(const fs::path& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot read benchmark CSV for analysis");
    std::string line;
    std::getline(in, line); // header
    std::vector<BenchRow> rows;
    // The analysis step is run immediately after benchmarking. Reconstruct only
    // the fields used by summaries/fits from the stable CSV column positions.
    while (std::getline(in, line)) {
        std::vector<std::string> cells;
        std::stringstream ss(line); std::string cell;
        while (std::getline(ss, cell, ',')) cells.push_back(cell);
        if (cells.size() < 49) throw std::runtime_error("benchmark CSV lacks sibling counts; regenerate results");
        BenchRow r;
        r.dataset = cells[0]; r.structure = cells[1]; r.distribution = cells[2];
        r.n = std::stoull(cells[3]); r.total_chars = std::stoull(cells[4]);
        r.build_median_ms = std::stod(cells[5]); r.build_iqr_ms = std::stod(cells[8]);
        r.exact_hit_avg_ns = std::stod(cells[10]);
        r.exact_miss_avg_ns = std::stod(cells[11]);
        r.exact_first_miss_avg_ns = std::stod(cells[12]);
        r.prefix_loc_avg_ns = std::stod(cells[13]); r.enumeration_avg_ns = std::stod(cells[14]);
        r.node_count = std::stoull(cells[17]); r.label_char_count = std::stoull(cells[18]); r.estimated_bytes = std::stoull(cells[19]);
        r.hit_stats.character_comparisons = std::stoull(cells[25]);
        r.hit_stats.node_visits = std::stoull(cells[26]);
        r.miss_stats.character_comparisons = std::stoull(cells[27]);
        r.miss_stats.node_visits = std::stoull(cells[28]);
        r.first_miss_stats.character_comparisons = std::stoull(cells[29]);
        r.first_miss_stats.node_visits = std::stoull(cells[30]);
        r.prefix_stats.character_comparisons = std::stoull(cells[31]);
        r.enumeration_stats.character_comparisons = std::stoull(cells[33]);
        r.longest_stats.character_comparisons = std::stoull(cells[36]);
        r.build_stats.sibling_inspections = std::stoull(cells[41]);
        r.hit_stats.sibling_inspections = std::stoull(cells[42]);
        r.miss_stats.sibling_inspections = std::stoull(cells[43]);
        r.first_miss_stats.sibling_inspections = std::stoull(cells[44]);
        r.prefix_stats.sibling_inspections = std::stoull(cells[45]);
        r.enumeration_stats.sibling_inspections = std::stoull(cells[46]);
        r.longest_stats.sibling_inspections = std::stoull(cells[47]);
        r.delete_stats.sibling_inspections = std::stoull(cells[48]);
        rows.push_back(std::move(r));
    }
    return rows;
}

void validate_paired_results(const std::vector<BenchRow>& rows) {
    std::map<std::string, std::map<std::string, const BenchRow*>> pairs;
    for (const auto& row : rows) pairs[row.dataset][row.structure] = &row;
    for (const auto& pair : pairs) {
        if (!pair.second.count("trie") || !pair.second.count("radix"))
            throw std::runtime_error("missing paired structure result for " + pair.first);
        const auto& trie = *pair.second.at("trie");
        const auto& radix = *pair.second.at("radix");
        if (!(radix.n <= radix.node_count && radix.node_count <= 2 * radix.n - 1))
            throw std::runtime_error("Radix node bound violated for " + pair.first);
        if (radix.label_char_count != trie.node_count)
            throw std::runtime_error("Radix label-character preservation invariant failed for " + pair.first);
        if (trie.hit_stats.character_comparisons != radix.hit_stats.character_comparisons ||
            trie.miss_stats.character_comparisons != radix.miss_stats.character_comparisons ||
            trie.first_miss_stats.character_comparisons != radix.first_miss_stats.character_comparisons ||
            trie.prefix_stats.character_comparisons != radix.prefix_stats.character_comparisons ||
            trie.enumeration_stats.character_comparisons != radix.enumeration_stats.character_comparisons ||
            trie.longest_stats.character_comparisons != radix.longest_stats.character_comparisons)
            throw std::runtime_error("paired query symbol attempts differ for " + pair.first);
        if (!trie.first_miss_stats.sibling_inspections || trie.first_miss_stats.sibling_inspections != radix.first_miss_stats.sibling_inspections)
            throw std::runtime_error("ordered first-child miss invariant failed for " + pair.first);
    }
}

} // namespace ta6404::experiment
