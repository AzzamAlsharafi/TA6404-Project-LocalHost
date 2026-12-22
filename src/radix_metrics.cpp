#include "radix_tree.hpp"
#include <functional>
#include <sstream>

namespace ta6404 {

std::size_t RadixTree::size() const { return key_count_; }
std::size_t RadixTree::node_count() const { return count_nodes(root_) - 1; }
std::size_t RadixTree::label_char_count() const { return count_label_chars(root_); }
std::size_t RadixTree::estimated_bytes() const { return estimate(root_); }
const OperationStats& RadixTree::stats() const { return stats_; }
void RadixTree::reset_stats() const { stats_.clear(); }
void RadixTree::set_instrumentation(bool enabled) const { instrument_ = enabled; }

void RadixTree::count_visit() const {
    if (instrument_) ++stats_.node_visits;
}

void RadixTree::count_lookup() const {
    if (instrument_) ++stats_.child_lookups;
}

void RadixTree::count_compare() const {
    if (instrument_) ++stats_.character_comparisons;
}

std::string RadixTree::debug_dump() const {
    std::ostringstream out;
    std::function<void(const Node&, std::size_t)> walk;
    walk = [&](const Node& node, std::size_t depth) {
        const std::string indent(depth * 2, ' ');
        out << indent << (depth == 0 ? "ROOT" : "NODE")
            << " terminal=" << (node.terminal ? "true" : "false")
            << " children=" << node.children.size();
        if (node.terminal) out << " weight=" << node.weight;
        out << '\n';

        for (const auto& item : node.children) {
            const auto& edge = item.second;
            out << indent << "  edge=\"" << encode_utf8(edge.label) << "\"\n";
            walk(*edge.child, depth + 1);
        }
    };

    walk(root_, 0);
    out << "keys=" << key_count_ << " nodes=" << node_count()
        << " label_chars=" << label_char_count() << '\n';
    return out.str();
}

bool RadixTree::validate_invariants(std::string* reason) const {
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
        if (!is_root && !node.terminal && node.children.size() == 1 && valid) {
            valid = false;
            issue = "uncompressed non-terminal unary node";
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
            const Edge& edge = item.second;
            if (edge.label.empty() && valid) {
                valid = false;
                issue = "empty edge label";
            }
            if (!edge.child && valid) {
                valid = false;
                issue = "null edge child";
            }
            if (!edge.label.empty() && item.first != edge.label.front() && valid) {
                valid = false;
                issue = "sibling key differs from first edge-label symbol";
            }
            if (edge.child) walk(*edge.child, false);
        }
    };

    walk(root_, true);
    if (valid && terminals != key_count_) {
        valid = false;
        issue = "terminal count differs from key_count";
    }
    if (valid && key_count_ > 0 && !(key_count_ <= node_count() && node_count() <= 2 * key_count_ - 1)) {
        valid = false;
        issue = "Radix node bound n <= R <= 2n-1 violated";
    }
    if (valid && key_count_ == 0 && node_count() != 0) {
        valid = false;
        issue = "empty tree has non-root nodes";
    }
    if (reason) *reason = valid ? "all Radix Tree invariants hold" : issue;
    return valid;
}

std::size_t RadixTree::count_nodes(const Node& node) {
    std::size_t total = 1;
    for (const auto& item : node.children) total += count_nodes(*item.second.child);
    return total;
}

std::size_t RadixTree::count_label_chars(const Node& node) {
    std::size_t total = 0;
    for (const auto& item : node.children) {
        total += item.second.label.size();
        total += count_label_chars(*item.second.child);
    }
    return total;
}

std::size_t RadixTree::estimate(const Node& node) {
    static const std::size_t sso_capacity = std::u32string{}.capacity();
    std::size_t bytes = sizeof(Node);
    bytes += node.children.estimated_link_bytes();
    for (const auto& item : node.children) {
        // Inline SSO storage is already counted inside sizeof(std::u32string);
        // only add heap buffer bytes when the label exceeds SSO capacity.
        const std::size_t cap = item.second.label.capacity();
        if (cap > sso_capacity) bytes += (cap + 1) * sizeof(char32_t);
        bytes += estimate(*item.second.child);
    }
    return bytes;
}

} // namespace ta6404
