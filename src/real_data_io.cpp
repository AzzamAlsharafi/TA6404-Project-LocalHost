#include "real_data_internal.hpp"
#include "trie.hpp"
#include "radix_tree.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <unordered_map>

namespace ta6404::real_data {

std::string lower_ascii(std::string s) {
    for (char& c : s) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 128) c = static_cast<char>(std::tolower(u));
    }
    return s;
}

std::string strip_cr(std::string s) {
    if (!s.empty() && s.back() == '\r') s.pop_back();
    return s;
}

bool starts_with(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

std::uint64_t fnv1a(const std::string& s) {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

double median(std::vector<double> v) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    const auto m = v.size() / 2;
    return v.size() % 2 ? v[m] : (v[m - 1] + v[m]) / 2.0;
}

std::unique_ptr<Index> make_index(const std::string& name) {
    if (name == "trie") return std::make_unique<StandardTrie>();
    if (name == "radix") return std::make_unique<RadixTree>();
    throw std::runtime_error("unknown index: " + name);
}

std::int64_t parse_positive_weight(const std::string& s, bool& ok) {
    if (s.empty()) { ok = false; return 0; }
    std::int64_t value = 0;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) { ok = false; return 0; }
        if (value > (std::numeric_limits<std::int64_t>::max() - (c - '0')) / 10) {
            ok = false; return 0;
        }
        value = value * 10 + (c - '0');
    }
    ok = true;
    return std::max<std::int64_t>(1, value);
}

std::vector<WeightedKey> load_background(const fs::path& path, std::size_t modulus,
                                         std::size_t& source_rows, std::size_t& selected_rows) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open background query file: " + path.string());
    if (modulus == 0) throw std::runtime_error("sample modulus must be positive");
    std::unordered_map<std::string, std::int64_t> counts;
    std::string line;
    source_rows = selected_rows = 0;
    while (std::getline(in, line)) {
        line = strip_cr(std::move(line));
        if (line.empty()) continue;
        ++source_rows;
        std::string query = line;
        std::int64_t weight = 1;
        const auto tab = line.rfind('\t');
        if (tab != std::string::npos) {
            bool valid = false;
            const auto parsed = parse_positive_weight(line.substr(tab + 1), valid);
            if (valid) { query = line.substr(0, tab); weight = parsed; }
        }
        query = lower_ascii(std::move(query));
        if (query.empty() || fnv1a(query) % modulus != 0) continue;
        ++selected_rows;
        auto& current = counts[query];
        if (current > std::numeric_limits<std::int64_t>::max() - weight)
            current = std::numeric_limits<std::int64_t>::max();
        else current += weight;
    }
    std::vector<WeightedKey> items;
    items.reserve(counts.size());
    for (auto& kv : counts) items.emplace_back(std::move(kv.first), kv.second);
    std::sort(items.begin(), items.end());
    return items;
}

std::vector<PairRow> load_pairs(const fs::path& path, std::size_t& malformed) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open prefix-query pair file: " + path.string());
    std::vector<PairRow> rows;
    std::string line;
    malformed = 0;
    while (std::getline(in, line)) {
        line = strip_cr(std::move(line));
        if (line.empty()) continue;
        std::size_t split = line.find('\t');
        std::string prefix, target;
        if (split != std::string::npos && split > 0 && split + 1 < line.size()) {
            prefix = line.substr(0, split);
            target = line.substr(split + 1);
        } else if (split == std::string::npos) {
            // Whitespace fallback: use the first space run whose suffix
            // starts with the prefix (case-insensitive ASCII). TSV is preferred.
            bool found = false;
            for (std::size_t pos = 1; pos < line.size();) {
                if (line[pos] != ' ') { ++pos; continue; }
                const auto start = pos;
                while (pos < line.size() && line[pos] == ' ') ++pos;
                const auto candidate_prefix = line.substr(0, start);
                const auto candidate_target = line.substr(pos);
                if (!candidate_target.empty() && starts_with(lower_ascii(candidate_target), lower_ascii(candidate_prefix))) {
                    prefix = candidate_prefix;
                    target = candidate_target;
                    found = true;
                    break;
                }
            }
            if (!found) { ++malformed; continue; }
        } else { ++malformed; continue; }
        prefix = lower_ascii(std::move(prefix));
        target = lower_ascii(std::move(target));
        if (prefix.empty() || target.empty() || !starts_with(target, prefix)) { ++malformed; continue; }
        rows.push_back({std::move(prefix), std::move(target)});
    }
    return rows;
}

std::vector<WeightedKey> load_wordlist(const fs::path& path, std::size_t& source_rows) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open wordlist: " + path.string());
    std::map<std::string, std::int64_t> unique;
    std::string line;
    source_rows = 0;
    const bool hunspell = path.extension() == ".dic";
    if (hunspell) std::getline(in, line); // dictionary header: entry count
    while (std::getline(in, line)) {
        line = strip_cr(std::move(line));
        if (line.empty() || line[0] == '#') continue;
        ++source_rows;
        if (hunspell) {
            // Use only ASCII alphabetic dictionary headwords, not affix flags or
            // morphology. Do not expand the .aff rules or treat flags as letters.
            line.resize(line.find_first_of("/ \t") == std::string::npos ? line.size() : line.find_first_of("/ \t"));
            if (line.empty() || !std::all_of(line.begin(), line.end(), [](unsigned char c) {
                return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
            })) continue;
        }
        line = lower_ascii(std::move(line));
        if (!line.empty()) unique.emplace(std::move(line), 1);
    }
    std::vector<WeightedKey> items;
    items.reserve(unique.size());
    for (auto& kv : unique) items.emplace_back(kv.first, kv.second);
    return items;
}

} // namespace ta6404::real_data
