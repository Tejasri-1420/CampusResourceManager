// backend/include/repositories/LabRepository.hpp
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "models/Lab.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class LabRepository : public Repository<models::Lab> {
public:
    using Repository::Repository;  // inherit the constructor (takes Database&)

    long long insert(models::Lab& lab) override;
    void update(const models::Lab& lab) override;

    std::optional<models::Lab> findByCode(const std::string& code) const;
    std::vector<models::Lab> findActive() const;

protected:
    const char* tableName() const noexcept override { return "labs"; }
    const char* selectColumns() const noexcept override {
        return "id, code, name, building, capacity, open_time, close_time, is_active";
    }
    const char* entityLabel() const noexcept override { return "Lab"; }
    models::Lab mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
