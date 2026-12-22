#include "trie.hpp"
#include "radix_tree.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <filesystem>

#include <utility>

using namespace ta6404;
static std::pair<long long, long long> read_rss_and_hwm() {
    long long rss = -1, hwm = -1;
#ifdef __linux__
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.rfind("VmRSS:", 0) == 0) rss = std::stoll(line.substr(6));
        else if (line.rfind("VmHWM:", 0) == 0) hwm = std::stoll(line.substr(6));
        if (rss >= 0 && hwm >= 0) break;
    }
#endif
    return {rss, hwm};
}
int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: peak_memory <trie|radix> <generated TSV>\n";
        return 2;
    }
    const std::string structure = argv[1];
    std::unique_ptr<Index> index;
    if (structure == "trie") index = std::make_unique<StandardTrie>();
    else if (structure == "radix") index = std::make_unique<RadixTree>();
    else return 2;
    std::ifstream in(argv[2]);
    if (!in) throw std::runtime_error("cannot read input");
    const auto [before_rss, before_peak] = read_rss_and_hwm();
    std::string row;
    // The generated file has no header: key<TAB>weight.
    while (std::getline(in, row)) {
        const auto tab = row.find('\t');
        if (tab == std::string::npos) throw std::runtime_error("invalid dataset row");
        index->insert(row.substr(0, tab), std::stoll(row.substr(tab+1)));
    }
    const auto [rss, peak] = read_rss_and_hwm();
    std::cout << std::filesystem::path(argv[2]).stem().string() << ',' << structure << ','
              << index->size() << ',' << before_rss << ',' << before_peak << ','
              << rss << ',' << peak << '\n';
}
