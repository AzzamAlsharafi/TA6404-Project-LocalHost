#include "trie.hpp"
#include <functional>
#include <sstream>

namespace ta6404 {

std::size_t StandardTrie::size() const { return key_count_; }
std::size_t StandardTrie::node_count() const { return count_nodes(root_) - 1; }
std::size_t StandardTrie::label_char_count() const { return node_count(); }
std::size_t StandardTrie::estimated_bytes() const { return estimate(root_); }
const OperationStats& StandardTrie::stats() const { return stats_; }
void StandardTrie::reset_stats() const { stats_.clear(); }
void StandardTrie::set_instrumentation(bool enabled) const { instrument_ = enabled; }

void StandardTrie::count_visit() const {
    if (instrument_) ++stats_.node_visits;
}

void StandardTrie::count_compare() const {
    if (instrument_) ++stats_.character_comparisons;
}

void StandardTrie::count_lookup() const {
    if (instrument_) ++stats_.child_lookups;
}

std::string StandardTrie::debug_dump() const {
    std::ostringstream out;
    std::function<void(const Node&, const std::u32string&, std::size_t)> walk;
    walk = [&](const Node& node, const std::u32string& path, std::size_t depth) {
        const std::string indent(depth * 2, ' ');
        out << indent << (depth == 0 ? "ROOT" : "NODE")
            << " prefix=\"" << encode_utf8(path) << "\""
            << " terminal=" << (node.terminal ? "true" : "false")
            << " children=" << node.children.size();
        if (node.terminal) out << " weight=" << node.weight;
        out << '\n';

        for (const auto& item : node.children) {
            out << indent << "  edge=\"" << encode_utf8(std::u32string(1, item.first)) << "\"\n";
            walk(*item.second, path + item.first, depth + 1);
        }
    };

    walk(root_, U"", 0);
    out << "keys=" << key_count_ << " nodes=" << node_count()
        << " label_chars=" << label_char_count() << '\n';
    return out.str();
}

bool StandardTrie::validate_invariants(std::string* reason) const {
    std::size_t terminals = 0;
    bool valid = true;
    std::string issue;

    std::function<void(const Node&, bool)> walk = [&](const Node& node, bool is_root) {
        if (node.terminal) {
            ++terminals;
            if (node.weight < 0 && valid) {
                valid = false;
                issue = "negative terminal weight";
            }
        }
        if (!is_root && !node.terminal && node.children.empty() && valid) {
            valid = false;
            issue = "dangling non-terminal leaf node";
        }
        bool first = true;
        char32_t previous = 0;
        for (const auto& item : node.children) {
            if (!first && item.first <= previous && valid) {
                valid = false;
                issue = "siblings are not strictly ordered";
            }
            first = false;
            previous = item.first;
            if (!item.second) {
                if (valid) {
                    valid = false;
                    issue = "null child pointer";
                }
                continue;
            }
            walk(*item.second, false);
        }
    };

    walk(root_, true);
    if (valid && terminals != key_count_) {
        valid = false;
        issue = "terminal count differs from key_count";
    }
    if (valid && node_count() != label_char_count()) {
        valid = false;
        issue = "Trie node count differs from represented character count";
    }
    if (reason) *reason = valid ? "all Standard Trie invariants hold" : issue;
    return valid;
}

std::size_t StandardTrie::count_nodes(const Node& node) {
    std::size_t total = 1;
    for (const auto& item : node.children) total += count_nodes(*item.second);
    return total;
}

std::size_t StandardTrie::estimate(const Node& node) {
    std::size_t bytes = sizeof(Node);
    bytes += node.children.estimated_link_bytes();
    for (const auto& item : node.children) bytes += estimate(*item.second);
    return bytes;
}

} // namespace ta6404
