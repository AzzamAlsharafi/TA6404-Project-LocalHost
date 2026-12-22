#ifndef TA6404_RADIX_TREE_HPP
#define TA6404_RADIX_TREE_HPP

#include "common.hpp"
#include <memory>
#include "ordered_children.hpp"

namespace ta6404 {

class RadixTree final : public Index {
    struct Node;
    struct Edge {
        std::u32string label;
        std::unique_ptr<Node> child;
    };
    struct Node {
        bool terminal = false;
        std::int64_t weight = 1;
        OrderedChildren<Edge> children;
    };

public:
    RadixTree() = default;

    bool insert(const std::string& key, std::int64_t weight = 1) override;
    bool erase(const std::string& key) override;
    bool contains(const std::string& key) const override;
    bool prefix_exists(const std::string& prefix) const override;
    std::vector<std::string> enumerate(const std::string& prefix) const override;
    std::string longest_prefix_match(const std::string& query) const override;

    std::size_t size() const override;
    std::size_t node_count() const override;
    std::size_t label_char_count() const override;
    std::size_t estimated_bytes() const override;
    const OperationStats& stats() const override;
    void reset_stats() const override;
    void set_instrumentation(bool enabled) const override;

    std::string debug_dump() const;
    bool validate_invariants(std::string* reason = nullptr) const;

protected:
    std::vector<WeightedKey> enumerate_weighted(const std::string& prefix) const override;
    std::int64_t weight_of(const std::string& key) const override;

private:
    Node root_;
    std::size_t key_count_ = 0;
    mutable OperationStats stats_;
    mutable bool instrument_ = false;

    std::uint64_t* sibling_counter() const { return instrument_ ? &stats_.sibling_inspections : nullptr; }
    void count_visit() const;
    void count_lookup() const;
    void count_compare() const;
    static std::size_t lcp(const std::u32string& key, std::size_t pos, const std::u32string& label);
    bool erase_rec(Node& node, const std::u32string& key, std::size_t pos, bool& removed);
    void collect(const Node& node, std::u32string& path, std::vector<std::string>& out) const;
    void collect_weighted(const Node& node, std::u32string& path, std::vector<WeightedKey>& out) const;
    static std::size_t count_nodes(const Node& node);
    static std::size_t count_label_chars(const Node& node);
    static std::size_t estimate(const Node& node);
};

} // namespace ta6404
#endif
