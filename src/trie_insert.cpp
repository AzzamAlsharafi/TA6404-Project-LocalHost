#include "trie.hpp"
#include <memory>

namespace ta6404 {

bool StandardTrie::insert(const std::string& key, std::int64_t weight) {
    const auto symbols = decode_utf8(key);
    if (symbols.empty()) throw std::invalid_argument("empty keys are not supported");
    if (weight < 0) throw std::invalid_argument("weight must be non-negative");

    Node* node = &root_;
    for (char32_t ch : symbols) {
        count_visit();
        count_compare();
        count_lookup();
        auto it = node->children.find(ch, sibling_counter());
        if (it == node->children.end()) {
            auto child = std::make_unique<Node>();
            it = node->children.emplace(ch, std::move(child), sibling_counter()).first;
        }
        node = it->second.get();
    }

    const bool is_new = !node->terminal;
    node->terminal = true;
    node->weight = weight;
    if (is_new) ++key_count_;
    return is_new;
}

} // namespace ta6404
