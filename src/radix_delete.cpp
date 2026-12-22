#include "radix_tree.hpp"

namespace ta6404 {

bool RadixTree::erase(const std::string& key) {
    const auto symbols = decode_utf8(key);
    if (symbols.empty()) return false;

    bool removed = false;
    erase_rec(root_, symbols, 0, removed);
    if (removed) --key_count_;
    return removed;
}

bool RadixTree::erase_rec(Node& node, const std::u32string& key,
                          std::size_t pos, bool& removed) {
    if (pos == key.size()) {
        if (!node.terminal) return false;
        node.terminal = false;
        removed = true;
        return node.children.empty();
    }

    count_visit();
    count_lookup();
    auto it = node.children.find(key[pos], sibling_counter());
    if (it == node.children.end()) return false;

    Edge& edge = it->second;
    for (std::size_t j = 0; j < edge.label.size(); ++j) {
        count_compare();
        if (pos + j >= key.size() || edge.label[j] != key[pos + j]) return false;
    }

    const bool child_empty = erase_rec(*edge.child, key, pos + edge.label.size(), removed);
    if (!removed) return false;

    if (child_empty) {
        node.children.erase(it, sibling_counter());
    } else if (!edge.child->terminal && edge.child->children.size() == 1) {
        auto only = edge.child->children.begin();
        edge.label += only->second.label;
        auto grandchild = std::move(only->second.child);
        edge.child = std::move(grandchild);
        if (instrument_) ++stats_.edge_merges;
    }

    return !node.terminal && node.children.empty();
}

} // namespace ta6404
