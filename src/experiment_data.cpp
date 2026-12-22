#include "experiment_internal.hpp"
#include "experiment_integrity.hpp"
#include <iostream>
#include <algorithm>
#include <fstream>
#include <numeric>
#include <set>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace ta6404::experiment {

bool starts_with(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

static std::string random_word(std::mt19937_64& rng, const std::string& alphabet,
                               int min_len, int max_len) {
    std::uniform_int_distribution<int> length_dist(min_len, max_len);
    std::uniform_int_distribution<std::size_t> char_dist(0, alphabet.size() - 1);
    const int len = length_dist(rng);
    std::string word;
    word.reserve(static_cast<std::size_t>(len));
    for (int i = 0; i < len; ++i) word.push_back(alphabet[char_dist(rng)]);
    return word;
}

static std::vector<std::int64_t> zipf_weights(std::size_t n, std::mt19937_64& rng,
                                              double xi = 1.0, bool jitter = true) {
    constexpr double beta = 2.7;
    std::vector<double> raw(n);
    const double peak = n ? std::pow(beta, -xi) : 1.0;
    std::uniform_real_distribution<double> jitter_dist(0.97, 1.03);
    std::vector<std::int64_t> result(n, 1);
    for (std::size_t i = 0; i < n; ++i) {
        const double scaled = std::pow(static_cast<double>(i) + beta, -xi) / peak * 1000.0;
        double adjusted = scaled;
        if (jitter && n > 1) adjusted *= jitter_dist(rng);
        result[i] = std::max<std::int64_t>(1, static_cast<std::int64_t>(adjusted));
    }
    return result;
}

std::vector<WeightedKey> make_random_average(std::size_t n, std::uint64_t seed) {
    const std::string alphabet = "abcdefghijklmnopqrstuvwxyz";
    std::mt19937_64 rng(seed);
    std::set<std::string> unique;
    const std::size_t budget = std::max<std::size_t>(64, n * 40);
    for (std::size_t attempt = 0; unique.size() < n && attempt < budget; ++attempt)
        unique.insert(random_word(rng, alphabet, 3, 12));
    if (unique.size() != n) throw std::runtime_error("random generator could not create requested unique keys");
    std::vector<std::string> words(unique.begin(), unique.end());
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), rng);
    auto ranked_weights = zipf_weights(n, rng, 1.0, true);
    std::vector<std::int64_t> weights(n, 1);
    for (std::size_t rank = 0; rank < n; ++rank) weights[order[rank]] = ranked_weights[rank];
    std::vector<WeightedKey> items;
    items.reserve(n);
    for (std::size_t i = 0; i < n; ++i) items.emplace_back(words[i], weights[i]);
    return items;
}

std::vector<WeightedKey> make_shared_stem(std::size_t n, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::unordered_set<std::string> seen;
    std::vector<WeightedKey> items;
    items.reserve(n);
    while (items.size() < n) {
        const std::string key = "autocomplete" + random_word(rng, "abcdefghijklmnopqrstuvwxyz", 12, 12);
        if (seen.insert(key).second) {
            std::uniform_int_distribution<int> weight(1, 1000);
            items.emplace_back(key, weight(rng));
        }
    }
    std::sort(items.begin(), items.end());
    return items;
}

static std::vector<WeightedKey> make_early_branch(std::size_t n, std::uint64_t seed) {
    if (n > 676) throw std::invalid_argument("early-branch dataset supports at most 676 keys");
    std::mt19937_64 rng(seed);
    std::vector<WeightedKey> items;
    items.reserve(n);
    std::uniform_int_distribution<int> weight(1, 1000);
    for (std::size_t i = 0; i < n; ++i) {
        const char a = static_cast<char>('a' + i / 26);
        const char b = static_cast<char>('a' + i % 26);
        const std::string key = std::string{a, b} + random_word(rng, "abcdefghijklmnopqrstuvwxyz", 10, 10);
        items.emplace_back(key, weight(rng));
    }
    std::sort(items.begin(), items.end());
    return items;
}

std::vector<WeightedKey> make_nested_prefix(std::size_t n) {
    const std::string alphabet = "abcdefghijklmnopqrstuvwxyz";
    std::string base;
    base.reserve(n);
    for (std::size_t i = 0; i < n; ++i) base.push_back(alphabet[i % alphabet.size()]);
    std::vector<WeightedKey> items;
    items.reserve(n);
    for (std::size_t i = 1; i <= n; ++i)
        items.emplace_back(base.substr(0, i), static_cast<std::int64_t>(n - i + 1));
    return items;
}

static std::vector<Query> make_queries(const std::vector<WeightedKey>& items,
                                       std::uint64_t seed, const std::string& distribution) {
    std::vector<std::string> keys;
    keys.reserve(items.size());
    for (const auto& item : items) keys.push_back(item.first);
    std::mt19937_64 rng(seed + 991);
    std::shuffle(keys.begin(), keys.end(), rng);
    if (keys.size() > 250) keys.resize(250);
    std::vector<Query> queries;
    queries.reserve(keys.size() * 6);
    for (const auto& key : keys) {
        queries.push_back({'S', key});
        queries.push_back({'M', key + "~not-found"});
        queries.push_back({'B', "!" + key});
        queries.push_back({'L', key + "~suffix"});
        std::size_t prefix_len = 1, enum_len = 1;
        if (distribution == "query-length-sweep") {
            prefix_len = enum_len = std::max<std::size_t>(1, key.size() / 2);
        } else if (distribution == "shared-stem-high-compression") {
            prefix_len = std::min<std::size_t>(key.size(), 5);
            enum_len = std::min<std::size_t>(key.size(), 14);
        } else if (distribution == "nested-prefix-low-compression") {
            prefix_len = enum_len = std::max<std::size_t>(1, key.size() - 2);
        } else {
            std::uniform_int_distribution<std::size_t> pd(1, std::min<std::size_t>(5, key.size()));
            prefix_len = pd(rng);
            enum_len = std::min<std::size_t>(key.size(), std::max<std::size_t>(prefix_len, 6));
        }
        queries.push_back({'P', key.substr(0, prefix_len)});
        queries.push_back({'E', key.substr(0, enum_len)});
    }
    return queries;
}

std::vector<DatasetCase> build_matrix(std::uint64_t base_seed) {
    const std::vector<std::size_t> scales{100, 500, 1000, 5000, 10000, 50000};
    std::vector<DatasetCase> cases;
    auto add = [&](std::string id, std::string distribution, std::string description,
                   std::uint64_t seed, std::vector<WeightedKey> items) {
        DatasetCase d;
        d.id = std::move(id); d.distribution = std::move(distribution);
        d.description = std::move(description); d.seed = seed; d.items = std::move(items);
        std::uint64_t qseed = 0;
        for (unsigned char c : d.id) qseed += c;
        d.query_seed = qseed + 991;
        d.queries = make_queries(d.items, qseed, d.distribution);
        cases.push_back(std::move(d));
    };
    for (auto n : scales) {
        const auto seed = base_seed + n;
        add("D0_" + std::to_string(n), "random-average",
            "Random lowercase words (3-12 symbols) with Zipf-shuffled positive weights", seed,
            make_random_average(n, seed));
        add("D2_" + std::to_string(n), "shared-stem-high-compression",
            "Keys share the literal stem 'autocomplete' followed by 12 random lowercase symbols", seed,
            make_shared_stem(n, seed));
        if (n <= 676)
            add("D3_" + std::to_string(n), "early-branch-high-branching",
                "Unique two-symbol prefixes followed by 10 random lowercase symbols", seed,
                make_early_branch(n, seed));
    }
    for (auto n : std::vector<std::size_t>{100, 250, 500, 1000})
        add("D4_" + std::to_string(n), "nested-prefix-low-compression",
            "Every key is a prefix of one repeated-alphabet base string", base_seed + n,
            make_nested_prefix(n));
    for (auto m : std::vector<std::size_t>{8, 16, 32, 64, 128, 256})
        add("M_" + std::to_string(m), "query-length-sweep",
            "One stored key of length m; isolates query length from dictionary size", base_seed + m,
            std::vector<WeightedKey>{{std::string(m, 'a'), 1}});
    return cases;
}

static std::vector<WeightedKey> parse_items(std::istream& in);
static std::vector<Query> parse_queries(std::istream& in);

std::vector<DatasetCase> load_matrix(const fs::path& results) {
    std::istringstream manifest(integrity::verified_input(results,"dataset_manifest.csv"));
    std::string line;
    std::getline(manifest, line);
    std::vector<DatasetCase> cases;
    std::set<std::string> ids;
    while (std::getline(manifest, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        // Manifest fields use CSV quoting, including doubled quotes.
        std::vector<std::string> fields;
        std::string field;
        bool quoted = false;
        for (std::size_t i=0; i<line.size(); ++i) {
            const char c=line[i];
            if (c=='"') {
                if (quoted && i+1<line.size() && line[i+1]=='"') { field+='"'; ++i; }
                else quoted=!quoted;
            } else if (c==',' && !quoted) { fields.push_back(field); field.clear(); }
            else field+=c;
        }
        fields.push_back(field);
        if (quoted || fields.size()!=11 || fields[0].find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos || fields[0].empty() || !ids.insert(fields[0]).second)
            throw std::runtime_error("invalid dataset manifest row");
        DatasetCase d;
        d.id=fields[0]; d.distribution=fields[1]; d.description=fields[8];
        d.seed=std::stoull(fields[4]); d.query_seed=std::stoull(fields[5]);
        if (fields[9]!="results/raw_data/"+d.id+".tsv" || fields[10]!="results/raw_data/"+d.id+"_queries.tsv")
            throw std::runtime_error("dataset manifest path mismatch: "+d.id);
        std::istringstream items(integrity::verified_input(results,"raw_data/"+d.id+".tsv"));
        std::istringstream queries(integrity::verified_input(results,"raw_data/"+d.id+"_queries.tsv"));
        d.items=parse_items(items);
        d.queries=parse_queries(queries);
        std::size_t chars=0;
        for (const auto& item:d.items) chars+=decode_utf8(item.first).size();
        if (d.items.size()!=std::stoull(fields[2]) || chars!=std::stoull(fields[3]) || d.queries.size()!=std::stoull(fields[7]))
            throw std::runtime_error("dataset manifest count mismatch: "+d.id);
        cases.push_back(std::move(d));
    }
    if (cases.size()!=24) throw std::runtime_error("expected 24 bundled datasets");
    std::cout << "SHA-256 verified: 49 synthetic input files.\n";
    return cases;
}

void write_dataset_files(const fs::path& root, const std::vector<DatasetCase>& cases) {
    const fs::path raw = root / "results" / "raw_data";
    fs::create_directories(raw);
    std::ofstream manifest(root / "results" / "dataset_manifest.csv", std::ios::binary);
    if (!manifest) throw std::runtime_error("cannot create dataset manifest");
    manifest << "dataset,distribution,n,total_chars,dataset_seed,query_seed,generator,query_count,description,data_file,query_file\n";
    for (const auto& d : cases) {
        const fs::path data_path = raw / (d.id + ".tsv");
        const fs::path query_path = raw / (d.id + "_queries.tsv");
        std::ofstream data(data_path, std::ios::binary), query(query_path, std::ios::binary);
        if (!data || !query) throw std::runtime_error("cannot write generated dataset: " + d.id);
        std::size_t total_chars = 0;
        for (const auto& item : d.items) {
            data << item.first << '\t' << item.second << '\n';
            total_chars += decode_utf8(item.first).size();
        }
        for (const auto& q : d.queries) query << q.type << '\t' << q.value << '\n';
        manifest << csv_quote(d.id) << ',' << csv_quote(d.distribution) << ',' << d.items.size() << ','
                 << total_chars << ',' << d.seed << ',' << d.query_seed << ','
                 << csv_quote("std::mt19937_64/cpp17-v1") << ',' << d.queries.size() << ','
                 << csv_quote(d.description) << ','
                 << csv_quote(std::string("results/raw_data/") + data_path.filename().string()) << ','
                 << csv_quote(std::string("results/raw_data/") + query_path.filename().string()) << '\n';
    }
}

static std::vector<WeightedKey> parse_items(std::istream& in) {
    std::vector<WeightedKey> items;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const auto tab = line.rfind('\t');
        if (tab == std::string::npos) throw std::runtime_error("dataset row must be key<TAB>weight");
        items.emplace_back(line.substr(0, tab), std::stoll(line.substr(tab + 1)));
    }
    return items;
}

static std::vector<Query> parse_queries(std::istream& in) {
    std::vector<Query> queries;
    std::string line;
    while (std::getline(in, line)) {
        if (line.size() >= 2 && line[1] == '\t') queries.push_back({line[0], line.substr(2)});
    }
    return queries;
}

std::vector<WeightedKey> read_items(const fs::path& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open dataset: " + path.string());
    return parse_items(in);
}
std::vector<Query> read_queries(const fs::path& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open query file: " + path.string());
    return parse_queries(in);
}

} // namespace ta6404::experiment
