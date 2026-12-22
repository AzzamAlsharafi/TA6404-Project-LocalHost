#include "radix_tree.hpp"
#include <memory>

namespace ta6404 {

bool RadixTree::insert(const std::string& key, std::int64_t weight) {
    const auto symbols = decode_utf8(key);
    if (symbols.empty()) throw std::invalid_argument("empty keys are not supported");
    if (weight < 0) throw std::invalid_argument("weight must be non-negative");

    Node* node = &root_;
    std::size_t pos = 0;
    while (pos < symbols.size()) {
        count_visit();
        count_lookup();
        auto it = node->children.find(symbols[pos], sibling_counter());

        if (it == node->children.end()) {
            Edge edge;
            edge.label = symbols.substr(pos);
            edge.child = std::make_unique<Node>();
            edge.child->terminal = true;
            edge.child->weight = weight;
            const auto first = edge.label.front();
            node->children.emplace(first, std::move(edge), sibling_counter());
            ++key_count_;
            return true;
        }

        Edge& edge = it->second;
        const std::size_t common = lcp(symbols, pos, edge.label);
        if (instrument_) {
            stats_.character_comparisons += common +
                (pos + common < symbols.size() && common < edge.label.size() ? 1 : 0);
        }

        if (common == edge.label.size()) {
            pos += common;
            node = edge.child.get();
            if (pos == symbols.size()) {
                const bool is_new = !node->terminal;
                node->terminal = true;
                node->weight = weight;
                if (is_new) ++key_count_;
                return is_new;
            }
            continue;
        }

        Edge old = std::move(edge);
        auto middle = std::make_unique<Node>();
        std::u32string common_label = old.label.substr(0, common);
        std::u32string old_suffix = old.label.substr(common);
        Edge old_child_edge{old_suffix, std::move(old.child)};
        middle->children.emplace(old_suffix.front(), std::move(old_child_edge), sibling_counter());
        edge = Edge{std::move(common_label), std::move(middle)};
        if (instrument_) ++stats_.edge_splits;

        pos += common;
        Node* middle_node = edge.child.get();
        if (pos == symbols.size()) {
            middle_node->terminal = true;
            middle_node->weight = weight;
        } else {
            std::u32string new_suffix = symbols.substr(pos);
            Edge new_edge;
            new_edge.label = new_suffix;
            new_edge.child = std::make_unique<Node>();
            new_edge.child->terminal = true;
            new_edge.child->weight = weight;
            middle_node->children.emplace(new_suffix.front(), std::move(new_edge), sibling_counter());
        }

        ++key_count_;
        return true;
    }

    return false;
}

std::size_t RadixTree::lcp(const std::u32string& key, std::size_t pos,
                           const std::u32string& label) {
    std::size_t i = 0;
    while (pos + i < key.size() && i < label.size() && key[pos + i] == label[i]) ++i;
    return i;
}

} // namespace ta6404
