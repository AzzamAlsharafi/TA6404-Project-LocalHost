#ifndef TA6404_ORDERED_CHILDREN_HPP
#define TA6404_ORDERED_CHILDREN_HPP

#include <forward_list>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace ta6404 {

// A first-child/next-sibling chain, sorted by the first symbol.
// Each list entry has exactly one next link; there is no hash table or tree map.
template<class T>
class OrderedChildren {
    using Entry = std::pair<char32_t, T>;
    using List = std::forward_list<Entry>;
    List entries_;
    std::size_t size_ = 0;
public:
    using iterator = typename List::iterator;
    using const_iterator = typename List::const_iterator;
    iterator begin() { return entries_.begin(); }
    iterator end() { return entries_.end(); }
    const_iterator begin() const { return entries_.begin(); }
    const_iterator end() const { return entries_.end(); }
    bool empty() const { return size_ == 0; }
    std::size_t size() const { return size_; }

    template<class Iter>
    static Iter scan(Iter it, Iter end, char32_t symbol, std::uint64_t* inspections) {
        for (; it != end; ++it) {
            if (inspections) ++*inspections;
            if (it->first == symbol) return it;
            if (it->first > symbol) break; // ordered early exit
        }
        return end;
    }
    iterator find(char32_t symbol, std::uint64_t* inspections = nullptr) {
        return scan(begin(), end(), symbol, inspections);
    }
    const_iterator find(char32_t symbol, std::uint64_t* inspections = nullptr) const {
        return scan(begin(), end(), symbol, inspections);
    }

    // Find the sorted insertion position, then link the new entry after its predecessor.
    std::pair<iterator, bool> emplace(char32_t symbol, T value, std::uint64_t* inspections = nullptr) {
        auto previous = entries_.before_begin();
        auto it = begin();
        for (; it != end(); ++it, ++previous) {
            if (inspections) ++*inspections;
            if (it->first == symbol) return {it, false};
            if (it->first > symbol) break;
        }
        ++size_;
        return {entries_.emplace_after(previous, symbol, std::move(value)), true};
    }

    // Locate the predecessor before unlinking. Count these sibling inspections too.
    void erase(iterator target, std::uint64_t* inspections = nullptr) {
        auto previous = entries_.before_begin();
        for (auto it = begin(); it != end(); ++it, ++previous) {
            if (inspections) ++*inspections;
            if (it == target) {
                entries_.erase_after(previous);
                --size_;
                return;
            }
        }
    }

    // Payload + next pointer per list entry, excluding allocator overhead/padding.
    std::size_t estimated_link_bytes() const {
        return size_ * (sizeof(Entry) + sizeof(void*));
    }
};
}
#endif
