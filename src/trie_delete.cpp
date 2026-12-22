#include "trie.hpp"

namespace ta6404 {

bool StandardTrie::erase(const std::string& key) {
    const auto symbols = decode_utf8(key);
    if (symbols.empty()) return false;

    bool removed = false;
    erase_rec(root_, symbols, 0, removed);
    if (removed) --key_count_;
    return removed;
}

bool StandardTrie::erase_rec(Node& node, const std::u32string& key,
                             std::size_t pos, bool& removed) {
    if (pos == key.size()) {
        if (!node.terminal) return false;
        node.terminal = false;
        removed = true;
        return node.children.empty();
    }

    count_visit();
    count_compare();
    count_lookup();
    auto it = node.children.find(key[pos], sibling_counter());
    if (it == node.children.end()) return false;

    const bool child_empty = erase_rec(*it->second, key, pos + 1, removed);
    if (removed && child_empty) node.children.erase(it, sibling_counter());
    return !node.terminal && node.children.empty();
}

} // namespace ta6404
