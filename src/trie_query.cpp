#include "trie.hpp"
#include <algorithm>

namespace ta6404 {

bool StandardTrie::contains(const std::string& key) const {
    const auto symbols = decode_utf8(key);
    if (symbols.empty()) return false;

    const Node* node = &root_;
    for (char32_t ch : symbols) {
        count_visit();
        count_compare();
        count_lookup();
        auto it = node->children.find(ch, sibling_counter());
        if (it == node->children.end()) return false;
        node = it->second.get();
    }
    return node->terminal;
}

bool StandardTrie::prefix_exists(const std::string& prefix) const {
    const auto symbols = decode_utf8(prefix);
    if (symbols.empty()) return key_count_ > 0;

    const Node* node = &root_;
    for (char32_t ch : symbols) {
        count_visit();
        count_compare();
        count_lookup();
        auto it = node->children.find(ch, sibling_counter());
        if (it == node->children.end()) return false;
        node = it->second.get();
    }
    return true;
}

std::vector<std::string> StandardTrie::enumerate(const std::string& prefix) const {
    const auto symbols = decode_utf8(prefix);
    const Node* node = &root_;
    for (char32_t ch : symbols) {
        count_visit();
        count_compare();
        count_lookup();
        auto it = node->children.find(ch, sibling_counter());
        if (it == node->children.end()) return {};
        node = it->second.get();
    }

    std::u32string path = symbols;
    std::vector<std::string> out;
    collect(*node, path, out);
    if (instrument_) {
        stats_.emitted_keys += out.size();
        for (const auto& item : out) stats_.emitted_symbols += decode_utf8(item).size();
    }
    return out;
}

std::string StandardTrie::longest_prefix_match(const std::string& query) const {
    const auto symbols = decode_utf8(query);
    const Node* node = &root_;
    std::size_t best = 0;

    for (std::size_t i = 0; i < symbols.size(); ++i) {
        count_visit();
        count_compare();
        count_lookup();
        auto it = node->children.find(symbols[i], sibling_counter());
        if (it == node->children.end()) break;
        node = it->second.get();
        if (node->terminal) best = i + 1;
    }

    return best ? encode_utf8(std::u32string_view(symbols).substr(0, best)) : std::string{};
}

std::vector<WeightedKey> StandardTrie::enumerate_weighted(const std::string& prefix) const {
    const auto symbols = decode_utf8(prefix);
    const Node* node = &root_;
    for (char32_t ch : symbols) {
        count_visit();
        count_compare();
        count_lookup();
        auto it = node->children.find(ch, sibling_counter());
        if (it == node->children.end()) return {};
        node = it->second.get();
    }

    std::u32string path = symbols;
    std::vector<WeightedKey> out;
    collect_weighted(*node, path, out);
    if (instrument_) {
        stats_.emitted_keys += out.size();
        for (const auto& item : out) stats_.emitted_symbols += decode_utf8(item.first).size();
    }
    return out;
}

std::int64_t StandardTrie::weight_of(const std::string& key) const {
    const auto symbols = decode_utf8(key);
    const Node* node = &root_;
    for (char32_t ch : symbols) {
        auto it = node->children.find(ch, nullptr);
        if (it == node->children.end()) return 0;
        node = it->second.get();
    }
    return node->terminal ? node->weight : 0;
}

void StandardTrie::collect(const Node& node, std::u32string& path,
                           std::vector<std::string>& out) const {
    count_visit();
    if (node.terminal) out.push_back(encode_utf8(path));

    for (const auto& item : node.children) {
        path.push_back(item.first);
        collect(*item.second, path, out);
        path.pop_back();
    }
}

void StandardTrie::collect_weighted(const Node& node, std::u32string& path,
                                    std::vector<WeightedKey>& out) const {
    count_visit();
    if (node.terminal) out.emplace_back(encode_utf8(path), node.weight);

    for (const auto& item : node.children) {
        path.push_back(item.first);
        collect_weighted(*item.second, path, out);
        path.pop_back();
    }
}

} // namespace ta6404
