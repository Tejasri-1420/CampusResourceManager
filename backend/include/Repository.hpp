#pragma once
// Repository<T>: a class template (Unit IV) that loads objects of type T
// from one database table. The SELECT code is written once here and reused
// by all four repositories; each derived class only says how to turn a
// database row into its own type (fromRow).
#include <string>
#include <utility>
#include <vector>

#include "Database.hpp"
#include "Errors.hpp"

namespace labops {

template <typename T>
class Repository {
public:
    Repository(Database& db, std::string table, std::string itemName)
        : db_(db), table_(std::move(table)), itemName_(std::move(itemName)) {}
    virtual ~Repository() = default;

    // Every row that matches the condition, e.g. findWhere("user_id = ?", {"6"})
    std::vector<T> findWhere(const std::string& condition, const std::vector<std::string>& params = {},
                             const std::string& orderBy = "id") const {
        std::vector<T> items;
        for (const Row& row :
             db_.query("SELECT * FROM " + table_ + " WHERE " + condition + " ORDER BY " + orderBy, params)) {
            items.push_back(fromRow(row));
        }
        return items;
    }

    std::vector<T> findAll(const std::string& orderBy = "id") const { return findWhere("1 = 1", {}, orderBy); }

    T findById(int id) const {
        std::vector<T> found = findWhere("id = ?", {std::to_string(id)});
        if (found.empty()) throw NotFoundError(itemName_ + " #" + std::to_string(id) + " was not found");
        return found.front();
    }

    int countWhere(const std::string& condition, const std::vector<std::string>& params = {}) const {
        return toInt(db_.query("SELECT COUNT(*) AS n FROM " + table_ + " WHERE " + condition, params)[0]["n"]);
    }

protected:
    virtual T fromRow(const Row& row) const = 0;  // each repository writes this one

    Database& db_;

private:
    std::string table_;     // table or view to read from
    std::string itemName_;  // used in error messages, e.g. "Booking"
};

}  // namespace labops
