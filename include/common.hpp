#ifndef TA6404_COMMON_HPP
#define TA6404_COMMON_HPP

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <queue>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ta6404 {

// The project counts Unicode code points as symbols. UTF-8 is used only at the
// file/API boundary so ASCII and multibyte test keys share the same semantics.
inline std::u32string decode_utf8(std::string_view input) {
    std::u32string out;
    for (std::size_t i = 0; i < input.size();) {
        const unsigned char c = static_cast<unsigned char>(input[i]);
        char32_t cp = 0;
        std::size_t width = 0;
        if (c <= 0x7F) { cp = c; width = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; width = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; width = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; width = 4; }
        else throw std::invalid_argument("invalid UTF-8 leading byte");
        if (i + width > input.size()) throw std::invalid_argument("truncated UTF-8 sequence");
        for (std::size_t j = 1; j < width; ++j) {
            const unsigned char d = static_cast<unsigned char>(input[i + j]);
            if ((d & 0xC0) != 0x80) throw std::invalid_argument("invalid UTF-8 continuation byte");
            cp = (cp << 6) | (d & 0x3F);
        }
        if ((width == 2 && cp < 0x80) || (width == 3 && cp < 0x800) ||
            (width == 4 && cp < 0x10000) || cp > 0x10FFFF ||
            (cp >= 0xD800 && cp <= 0xDFFF)) {
            throw std::invalid_argument("non-canonical UTF-8 sequence");
        }
        out.push_back(cp);
        i += width;
    }
    return out;
}

inline std::string encode_utf8(std::u32string_view input) {
    std::string out;
    for (char32_t cp : input) {
        if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
        else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

struct OperationStats {
    // Query traversals: attempted query symbols (including the first
    // failed symbol), once per symbol; sibling-entry tests are separate.
    // Updates record their own label/transition work.
    std::uint64_t character_comparisons = 0;
    std::uint64_t node_visits = 0;
    std::uint64_t child_lookups = 0;
    std::uint64_t sibling_inspections = 0;
    std::uint64_t edge_splits = 0;
    std::uint64_t edge_merges = 0;
    std::uint64_t emitted_keys = 0;
    std::uint64_t emitted_symbols = 0;

    void clear() { *this = OperationStats{}; }
};

using WeightedKey = std::pair<std::string, std::int64_t>;

class Index {
public:
    virtual ~Index() = default;
    virtual bool insert(const std::string& key, std::int64_t weight = 1) = 0;
    virtual bool erase(const std::string& key) = 0;
    virtual bool contains(const std::string& key) const = 0;
    virtual bool prefix_exists(const std::string& prefix) const = 0;
    virtual std::vector<std::string> enumerate(const std::string& prefix) const = 0;
    virtual std::string longest_prefix_match(const std::string& query) const = 0;
    virtual std::size_t size() const = 0;
    virtual std::size_t node_count() const = 0;       // excludes the root
    virtual std::size_t label_char_count() const = 0; // represented transitions
    virtual std::size_t estimated_bytes() const = 0;
    virtual const OperationStats& stats() const = 0;
    virtual void reset_stats() const = 0;
    virtual void set_instrumentation(bool enabled) const = 0;

    std::vector<WeightedKey> top_k(const std::string& prefix, std::size_t k) const {
        if (k == 0) return {};
        auto items = enumerate_weighted(prefix);
        const auto better = [](const WeightedKey& a, const WeightedKey& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first < b.first;
        };
        // Keep the worst currently selected item at heap.top(), so a better
        // candidate can replace it in O(log k).
        std::priority_queue<WeightedKey, std::vector<WeightedKey>, decltype(better)> heap(better);
        for (auto& item : items) {
            if (heap.size() < k) heap.push(std::move(item));
            else if (better(item, heap.top())) { heap.pop(); heap.push(std::move(item)); }
        }
        std::vector<WeightedKey> result;
        result.reserve(heap.size());
        while (!heap.empty()) { result.push_back(heap.top()); heap.pop(); }
        std::sort(result.begin(), result.end(), better);
        return result;
    }

protected:
    virtual std::vector<WeightedKey> enumerate_weighted(const std::string& prefix) const = 0;
    virtual std::int64_t weight_of(const std::string& key) const = 0;
};

} // namespace ta6404
#endif
