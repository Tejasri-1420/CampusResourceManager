#pragma once
// The list of equipment and labs.
#include <memory>
#include <string>
#include <vector>

#include "Repositories.hpp"

namespace labops {

class InventoryService {
public:
    explicit InventoryService(ResourceRepository& resources) : resources_(resources) {}

    std::vector<std::shared_ptr<Resource>> list() const;

    // Function overloading (Unit II): two functions with the same name, told
    // apart by their parameters. Both are for admins only.
    std::shared_ptr<Resource> add(const User& admin, const Equipment& equipment);
    std::shared_ptr<Resource> add(const User& admin, const Lab& lab);

    // Reads equipment and labs from a CSV file (Unit V: file input).
    // Returns how many were added.
    int importCsv(const std::string& path);

private:
    std::shared_ptr<Resource> save(const User& admin, const Resource& resource);

    ResourceRepository& resources_;
};

}  // namespace labops
