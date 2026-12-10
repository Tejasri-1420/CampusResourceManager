// backend/include/util/Algorithms.hpp
//
// Small generic helpers, written once as FUNCTION TEMPLATES and used with
// many different types (bookings, equipment, tickets, users ...).
#pragma once

#include <iterator>
#include <map>
#include <type_traits>
#include <utility>

namespace crm::util {

// Counts the items of any container by a key that `keyOf` computes:
//   countBy(bookings, [](const Booking& b) { return b.status(); })
//   -> std::map<BookingStatus, int>{ {Pending, 3}, {Approved, 2}, ... }
// The map's key type is DEDUCED from what the lambda returns.
template <typename Container, typename KeyFunction>
auto countBy(const Container& items, KeyFunction keyOf) {
    using Key = std::decay_t<decltype(keyOf(*std::begin(items)))>;
    std::map<Key, int> counts;
    for (const auto& item : items) ++counts[keyOf(item)];
    return counts;
}

// counts[key], or 0 when the key never occurred (std::map::operator[]
// would insert it, and isn't available on a const map anyway).
template <typename Key>
int countOf(const std::map<Key, int>& counts, const Key& key) {
    const auto found = counts.find(key);
    return found == counts.end() ? 0 : found->second;
}

}  // namespace crm::util
