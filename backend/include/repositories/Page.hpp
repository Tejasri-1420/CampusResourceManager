// backend/include/repositories/Page.hpp
//
// One page of results, e.g. "equipment 21-40 of 57".
//
// Template parameters:
//   T        - a TYPE parameter (what the page holds)
//   PageSize - a NON-TYPE parameter (a compile-time number) with a
//              DEFAULT argument: Page<Equipment> means Page<Equipment, 20>.
#pragma once

#include <cstddef>
#include <ostream>
#include <vector>

namespace crm::repositories {

template <typename T, std::size_t PageSize = 20>
struct Page {
    // Checked by the compiler: Page<Lab, 0> would not compile.
    static_assert(PageSize > 0 && PageSize <= 100, "PageSize must be between 1 and 100");

    static constexpr std::size_t kPageSize = PageSize;

    std::vector<T> items;
    std::size_t pageNumber = 1;  // starts at 1
    std::size_t totalItems = 0;

    std::size_t totalPages() const noexcept { return (totalItems + PageSize - 1) / PageSize; }
    bool hasNext() const noexcept { return pageNumber < totalPages(); }

    // FRIEND function defined inside a class template: one operator<< is
    // generated for each Page<T, N> that the program uses.
    friend std::ostream& operator<<(std::ostream& out, const Page& page) {
        return out << "page " << page.pageNumber << '/' << page.totalPages() << " ("
                   << page.items.size() << " of " << page.totalItems << " items)";
    }
};

}  // namespace crm::repositories
