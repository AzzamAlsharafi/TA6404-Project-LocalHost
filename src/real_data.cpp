#include "real_data_internal.hpp"
#include "trie.hpp"
#include "radix_tree.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

using namespace ta6404::real_data;

namespace ta6404::real_data {

int self_test() {
    const fs::path temp = fs::temp_directory_path() / "ta6404_realdata_selftest";
    fs::create_directories(temp);
    const auto bg = temp / "background.txt";
    const auto test = temp / "test.tsv";
    { std::ofstream o(bg); o << "apple\napple\napricot\nbanana\nblueberry\n"; }
    { std::ofstream o(test); o << "ap\tapple\napricot\tapricot\nba   banana\nBL blueberry\nno\tbanana\n"; }
    std::size_t rows = 0, selected = 0, malformed = 0;
    const auto items = load_background(bg, 1, rows, selected);
    const auto pairs = load_pairs(test, malformed);
    if (rows != 5 || items.size() != 4 || pairs.size() != 4 || malformed != 1)
        throw std::runtime_error("real-data parser self-test failed");
    ta6404::StandardTrie trie; ta6404::RadixTree radix;
    for (const auto& item : items) { trie.insert(item.first, item.second); radix.insert(item.first, item.second); }
    for (const auto& p : pairs) {
        if (trie.prefix_exists(p.prefix) != radix.prefix_exists(p.prefix) ||
            trie.top_k(p.prefix, 10) != radix.top_k(p.prefix, 10))
            throw std::runtime_error("real-data paired-output self-test failed");
    }
    auto a = evaluate_qac("trie", items, pairs, rows, 2);
    auto b = evaluate_qac("radix", items, pairs, rows, 2);
    if (a.candidate_digest != b.candidate_digest || a.target_coverage != 1.0 || b.target_coverage != 1.0 ||
        a.hit10 != 1.0 || b.hit10 != 1.0 || std::abs(a.mrr-b.mrr)>1e-12)
        throw std::runtime_error("QAC fixture result mismatch");
    a.sample_modulus=b.sample_modulus=1;
    write_qac_results(temp,{a,b},selected,malformed);
    std::ifstream result(temp/"results/real_qac_summary.csv");
    std::string row;
    int lines=0;
    while (std::getline(result,row)) ++lines;
    if (lines!=3) throw std::runtime_error("QAC fixture CSV mismatch");
    result.close();
    std::error_code ec; fs::remove_all(temp, ec);
    return 0;
}

} // namespace ta6404::real_data

int main(int argc, char** argv) {
    try {
        std::map<std::string, std::string> args;
        for (int i = 1; i < argc; ++i) {
            const std::string key = argv[i];
            if (key == "--help") {
                std::cout << "Usage:\n"
                          << "  phase2_real_data --mode self-test\n"
                          << "  phase2_real_data --mode qac --background FILE --test FILE [--sample-modulus N] [--repeats N] [--root DIR]\n"
                          << "  phase2_real_data --mode wordlist --input FILE [--repeats N] [--root DIR]\n";
                return 0;
            }
            if (i + 1 < argc) args[key] = argv[++i];
        }
        const std::string mode = args.count("--mode") ? args["--mode"] : "self-test";
        const fs::path root = args.count("--root") ? fs::path(args["--root"]) : fs::current_path();
        const int repeats = args.count("--repeats") ? std::max(1, std::stoi(args["--repeats"])) : 5;
        if (mode == "self-test") return self_test();
        if (mode == "wordlist") {
            if (!args.count("--input")) throw std::runtime_error("--input is required for wordlist mode");
            run_wordlist(root, args["--input"], repeats);
            return 0;
        }
        if (mode == "qac") {
            if (!args.count("--background") || !args.count("--test"))
                throw std::runtime_error("--background and --test are required for qac mode");
            const std::size_t modulus = args.count("--sample-modulus") ? std::stoull(args["--sample-modulus"]) : 32;
            std::size_t background_rows = 0, selected_rows = 0, malformed = 0;
            auto items = load_background(args["--background"], modulus, background_rows, selected_rows);
            auto pairs = load_pairs(args["--test"], malformed);
            if (items.empty() || pairs.empty()) throw std::runtime_error("QAC input produced no usable keys or test pairs");
            std::cout << "AOL SIGIR 2017 QAC: background_rows=" << background_rows
                      << " sampled_rows=" << selected_rows << " unique_keys=" << items.size()
                      << " test_pairs=" << pairs.size() << " malformed_pairs=" << malformed
                      << " sample_modulus=" << modulus << '\n';
            auto trie = evaluate_qac("trie", items, pairs, background_rows, repeats);
            auto radix = evaluate_qac("radix", items, pairs, background_rows, repeats);
            trie.sampled_rows = radix.sampled_rows = selected_rows;
            trie.sample_modulus = radix.sample_modulus = modulus;
            if (trie.candidate_digest != radix.candidate_digest ||
                std::abs(trie.target_coverage - radix.target_coverage) > 1e-12 ||
                std::abs(trie.mrr - radix.mrr) > 1e-12 ||
                std::abs(trie.hit10 - radix.hit10) > 1e-12)
                throw std::runtime_error("Trie and Radix QAC recommendation outputs differ");
            write_qac_results(root, {trie, radix}, selected_rows, malformed);
            return 0;
        }
        throw std::runtime_error("unknown mode: " + mode);
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << '\n';
        return 1;
    }
}
