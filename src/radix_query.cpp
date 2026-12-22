#include "radix_tree.hpp"
#include <algorithm>

namespace ta6404 {

bool RadixTree::contains(const std::string& key) const {
    const auto symbols = decode_utf8(key);
    if (symbols.empty()) return false;

    const Node* node = &root_;
    std::size_t pos = 0;
    while (pos < symbols.size()) {
        count_visit();
        count_lookup();
        auto it = node->children.find(symbols[pos], sibling_counter());
        if (it == node->children.end()) { count_compare(); return false; }

        const auto& label = it->second.label;
        const auto available = std::min(label.size(), symbols.size() - pos);
        for (std::size_t j = 0; j < available; ++j) {
            count_compare();
            if (label[j] != symbols[pos + j]) return false;
        }
        if (available != label.size()) return false;
        pos += label.size();
        node = it->second.child.get();
    }
    return node->terminal;
}

bool RadixTree::prefix_exists(const std::string& prefix) const {
    const auto symbols = decode_utf8(prefix);
    if (symbols.empty()) return key_count_ > 0;

    const Node* node = &root_;
    std::size_t pos = 0;
    while (pos < symbols.size()) {
        count_visit();
        count_lookup();
        auto it = node->children.find(symbols[pos], sibling_counter());
        if (it == node->children.end()) { count_compare(); return false; }

        const auto& label = it->second.label;
        std::size_t j = 0;
        while (j < label.size() && pos < symbols.size()) {
            count_compare();
            if (label[j] != symbols[pos]) return false;
            ++j;
            ++pos;
        }
        if (pos == symbols.size()) return true;
        if (j != label.size()) return false;
        node = it->second.child.get();
    }
    return true;
}

std::vector<std::string> RadixTree::enumerate(const std::string& prefix) const {
    const auto symbols = decode_utf8(prefix);
    const Node* node = &root_;
    std::size_t pos = 0;
    std::u32string full_path;

    while (pos < symbols.size()) {
        count_visit();
        count_lookup();
        auto it = node->children.find(symbols[pos], sibling_counter());
        if (it == node->children.end()) { count_compare(); return {}; }

        const auto& label = it->second.label;
        std::size_t j = 0;
        while (j < label.size() && pos < symbols.size()) {
            count_compare();
            if (label[j] != symbols[pos]) return {};
            ++j;
            ++pos;
        }
        if (pos == symbols.size()) {
            full_path += label;
            node = it->second.child.get();
            break;
        }
        if (j != label.size()) return {};
        full_path += label;
        node = it->second.child.get();
    }

    if (symbols.empty()) full_path.clear();
    std::vector<std::string> out;
    collect(*node, full_path, out);
    if (instrument_) {
        stats_.emitted_keys += out.size();
        for (const auto& item : out) stats_.emitted_symbols += decode_utf8(item).size();
    }
    return out;
}

std::string RadixTree::longest_prefix_match(const std::string& query) const {
    const auto symbols = decode_utf8(query);
    const Node* node = &root_;
    std::size_t pos = 0;
    std::size_t best = 0;

    while (pos < symbols.size()) {
        count_visit();
        count_lookup();
        auto it = node->children.find(symbols[pos], sibling_counter());
        if (it == node->children.end()) { count_compare(); break; }

        const auto& label = it->second.label;
        std::size_t j = 0;
        while (j < label.size() && pos < symbols.size()) {
            count_compare();
            if (label[j] != symbols[pos]) {
                return best ? encode_utf8(std::u32string_view(symbols).substr(0, best)) : std::string{};
            }
            ++j;
            ++pos;
        }
        if (j != label.size()) break;
        node = it->second.child.get();
        if (node->terminal) best = pos;
    }

    return best ? encode_utf8(std::u32string_view(symbols).substr(0, best)) : std::string{};
}

std::vector<WeightedKey> RadixTree::enumerate_weighted(const std::string& prefix) const {
    const auto symbols = decode_utf8(prefix);
    const Node* node = &root_;
    std::size_t pos = 0;
    std::u32string full_path;

    while (pos < symbols.size()) {
        count_visit();
        count_lookup();
        auto it = node->children.find(symbols[pos], sibling_counter());
        if (it == node->children.end()) { count_compare(); return {}; }

        const auto& label = it->second.label;
        std::size_t j = 0;
        while (j < label.size() && pos < symbols.size()) {
            count_compare();
            if (label[j] != symbols[pos]) return {};
            ++j;
            ++pos;
        }
        if (pos == symbols.size()) {
            full_path += label;
            node = it->second.child.get();
            break;
        }
        if (j != label.size()) return {};
        full_path += label;
        node = it->second.child.get();
    }

    if (symbols.empty()) full_path.clear();
    std::vector<WeightedKey> out;
    collect_weighted(*node, full_path, out);
    if (instrument_) {
        stats_.emitted_keys += out.size();
        for (const auto& item : out) stats_.emitted_symbols += decode_utf8(item.first).size();
    }
    return out;
}

std::int64_t RadixTree::weight_of(const std::string& key) const {
    const auto symbols = decode_utf8(key);
    const Node* node = &root_;
    std::size_t pos = 0;

    while (pos < symbols.size()) {
        auto it = node->children.find(symbols[pos], nullptr);
        if (it == node->children.end()) return 0;
        const auto& label = it->second.label;
        if (pos + label.size() > symbols.size() ||
            !std::equal(label.begin(), label.end(),
                        symbols.begin() + static_cast<std::ptrdiff_t>(pos))) return 0;
        pos += label.size();
        node = it->second.child.get();
    }
    return node->terminal ? node->weight : 0;
}

void RadixTree::collect(const Node& node, std::u32string& path,
                        std::vector<std::string>& out) const {
    count_visit();
    if (node.terminal) out.push_back(encode_utf8(path));

    for (const auto& item : node.children) {
        const auto& edge = item.second;
        path += edge.label;
        collect(*edge.child, path, out);
        path.resize(path.size() - edge.label.size());
    }
}

void RadixTree::collect_weighted(const Node& node, std::u32string& path,
                                 std::vector<WeightedKey>& out) const {
    count_visit();
    if (node.terminal) out.emplace_back(encode_utf8(path), node.weight);

    for (const auto& item : node.children) {
        const auto& edge = item.second;
        path += edge.label;
        collect_weighted(*edge.child, path, out);
        path.resize(path.size() - edge.label.size());
    }
}

} // namespace ta6404
