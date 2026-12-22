#include "experiment_internal.hpp"
#include "experiment_integrity.hpp"
#include "trie.hpp"
#include "radix_tree.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ta6404::experiment {

void generate_and_benchmark(const fs::path& root, int repeats, std::uint64_t seed, const fs::path& input) {
    const auto cases = input.empty() ? build_matrix(seed) : load_matrix(input);
    fs::create_directories(root / "results" / "raw_data");
    write_dataset_files(root, cases);
    std::vector<BenchRow> rows;
    rows.reserve(cases.size() * 2);
    for (const auto& generated : cases) {
        DatasetCase d = generated;
        d.items = read_items(root / "results" / "raw_data" / (d.id + ".tsv"));
        d.queries = read_queries(root / "results" / "raw_data" / (d.id + "_queries.tsv"));
        std::cout << d.id << " keys=" << d.items.size() << " queries=" << d.queries.size() << '\n';
        for (const std::string structure : {"trie", "radix"}) {
            auto row = run_one(d, structure, repeats);
            std::cout << "  " << structure << " nodes=" << row.node_count
                      << " estimated_bytes=" << row.estimated_bytes << '\n';
            rows.push_back(std::move(row));
        }
    }
    validate_paired_results(rows);
    write_benchmark_csv(root / "results" / "cpp_benchmarks.csv", rows);
    write_comparison_summary(root, rows);
    write_scaling_analysis(root, rows);
}

void analyse_existing(const fs::path& root) {
    auto rows = read_benchmark_csv(root / "results" / "cpp_benchmarks.csv");
    if (rows.empty()) throw std::runtime_error("no benchmark rows found; run --mode all first");
    validate_paired_results(rows);
    write_comparison_summary(root, rows);
    write_scaling_analysis(root, rows);
}

int self_test(const fs::path& fixed_input) {
    using integrity::sha256;
    if (sha256("")!="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" ||
        sha256("abc")!="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" ||
        sha256(std::string(1000000,'a'))!="cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0")
        throw std::runtime_error("SHA-256 known-answer test failed");
    if (!fixed_input.empty()) {
        if (load_matrix(fixed_input).size()!=24)
            throw std::runtime_error("fixed input verification failed");
        // Copy a small fixture and change one byte without changing file length.
        // The loader must reject the raw TSV before attempting other inputs.
        const auto fixture=fs::temp_directory_path()/("localhost-integrity-"+std::to_string(std::random_device{}()));
        if (!fs::create_directory(fixture)) throw std::runtime_error("cannot create integrity test fixture");
        struct Cleanup {
            fs::path path;
            ~Cleanup() { std::error_code ec; fs::remove_all(path,ec); }
        } cleanup{fixture};
        fs::create_directory(fixture/"raw_data");
        fs::copy_file(fixed_input/"dataset_manifest.csv",fixture/"dataset_manifest.csv");
        auto bytes=integrity::verified_input(fixed_input,"raw_data/D0_100.tsv");
        bytes[0]=bytes[0]=='a'?'b':'a';
        {
            std::ofstream out(fixture/"raw_data/D0_100.tsv",std::ios::binary);
            out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));
            if (!out) throw std::runtime_error("cannot write integrity test fixture");
        }
        bool rejected=false;
        try { (void)load_matrix(fixture); }
        catch (const std::runtime_error& e) {
            rejected=std::string(e.what()).find("SHA-256 input mismatch:")!=std::string::npos &&
                     std::string(e.what()).find("D0_100.tsv")!=std::string::npos;
        }
        if (!rejected) throw std::runtime_error("modified raw input was not rejected");
    }
    // Deterministic data generation, shape invariants and a known log-log slope.
    const auto a = make_random_average(100, 123456);
    const auto b = make_random_average(100, 123456);
    if (a != b || a.size() != 100) throw std::runtime_error("dataset determinism test failed");
    const auto stem = make_shared_stem(100, 123456);
    for (const auto& item : stem) if (!starts_with(item.first, "autocomplete")) throw std::runtime_error("shared-stem invariant failed");
    const auto nested = make_nested_prefix(100);
    for (std::size_t i = 0; i < nested.size(); ++i)
        if (nested[i].first.size() != i + 1 || (i && !starts_with(nested[i].first, nested[i - 1].first)))
            throw std::runtime_error("nested-prefix invariant failed");
    std::vector<double> xs{10, 100, 1000, 10000};
    std::vector<double> ys{100, 10000, 1000000, 100000000};
    const auto fit = fit_log_log(xs, ys, 2.0);
    if (!fit.valid || std::abs(fit.slope - 2.0) > 1e-9 || fit.verdict != "consistent")
        throw std::runtime_error("OLS/log-log self-test failed");

    // Explicit best-, average- and worst-path checks for both structures.
    for (const std::string structure : {"trie", "radix"}) {
        auto index = make_index(structure);
        const std::string key(32, 'a');
        index->insert(key, 1);
        auto measure = [&](const std::string& query) {
            index->reset_stats();
            index->set_instrumentation(true);
            const bool found = index->contains(query);
            index->set_instrumentation(false);
            return std::make_pair(found, index->stats());
        };
        const auto best = measure("!" + key);
        const auto average = measure(key);
        const auto worst = measure(key + "~not-found");
        if (best.first || best.second.node_visits != 1 || best.second.sibling_inspections != 1)
            throw std::runtime_error("best-case first-symbol miss invariant failed");
        if (!average.first || average.second.character_comparisons != 32)
            throw std::runtime_error("average successful-lookup character work failed");
        if (worst.first || worst.second.character_comparisons < 32)
            throw std::runtime_error("worst-case late-mismatch character work failed");
        if (structure == "trie") {
            if (average.second.node_visits != 32 || worst.second.node_visits != 33)
                throw std::runtime_error("Standard Trie path-visit invariant failed");
        } else {
            if (average.second.node_visits != 1 || worst.second.node_visits != 2)
                throw std::runtime_error("Radix Tree path-compression visit invariant failed");
        }
    }
    return 0;
}

} // namespace ta6404::experiment

using namespace ta6404::experiment;

int main(int argc, char** argv) {
    try {
        std::map<std::string, std::string> args;
        for (int i = 1; i < argc; ++i) {
            const std::string key = argv[i];
            if (key == "--help") {
                std::cout << "Usage: phase2_experiment --mode all|analyse|self-test|verify-input [--root DIR] [--repeats N] [--input RESULTS_DIR | --seed N]\n";
                return 0;
            }
            if (i + 1 < argc) args[key] = argv[++i];
        }
        const std::string mode = args.count("--mode") ? args["--mode"] : "all";
        const fs::path root = args.count("--root") ? fs::path(args["--root"]) : (mode == "all" ? fs::path("output/experiment") : fs::current_path());
        const int repeats = args.count("--repeats") ? std::stoi(args["--repeats"]) : 5;
        const std::uint64_t seed = args.count("--seed") ? std::stoull(args["--seed"]) : 20261204ULL;
        if (repeats < 2 || repeats > 100) throw std::invalid_argument("repeats must be between 2 and 100");
        if (mode == "self-test") return self_test(args.count("--input") ? fs::path(args["--input"]) : fs::path{});
        if (mode == "verify-input") {
            if (args.count("--seed")) throw std::invalid_argument("verify-input requires fixed inputs");
            load_matrix(args.count("--input") ? args["--input"] : "results");
            return 0;
        }
        if (mode == "all") {
            if (args.count("--seed") && args.count("--input"))
                throw std::invalid_argument("choose --seed or --input, not both");
            const auto input = args.count("--seed") ? fs::path{} : fs::path(args.count("--input") ? args["--input"] : "results");
            if (!input.empty() && fs::weakly_canonical(input) == fs::weakly_canonical(root/"results"))
                throw std::invalid_argument("choose a separate --root for benchmark output");
            generate_and_benchmark(root, repeats, seed, input);
        }
        else if (mode == "analyse") analyse_existing(root);
        else throw std::invalid_argument("unknown mode: " + mode);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << '\n';
        return 1;
    }
}
