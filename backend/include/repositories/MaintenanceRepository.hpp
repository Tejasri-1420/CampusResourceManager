// backend/include/repositories/MaintenanceRepository.hpp
#pragma once

#include <vector>

#include "models/MaintenanceRequest.hpp"
#include "repositories/Repository.hpp"

namespace crm::repositories {

class MaintenanceRepository : public Repository<models::MaintenanceRequest> {
public:
    using Repository::Repository;

    long long insert(models::MaintenanceRequest& request) override;
    void update(const models::MaintenanceRequest& request) override;

    // OPEN / ASSIGNED / IN_PROGRESS tickets (loaded into MaintenanceQueue).
    std::vector<models::MaintenanceRequest> findOpen() const;
    std::vector<models::MaintenanceRequest> findByTechnician(long long technicianId) const;
    std::vector<models::MaintenanceRequest> findByEquipment(long long equipmentId) const;
    std::vector<models::MaintenanceRequest> findByReporter(long long userId) const;

protected:
    const char* tableName() const noexcept override { return "maintenance"; }
    const char* selectColumns() const noexcept override {
        return "id, equipment_id, reported_by, technician_id, priority, status, description, "
               "resolution_note, reported_at, resolved_at";
    }
    const char* entityLabel() const noexcept override { return "Maintenance request"; }
    models::MaintenanceRequest mapRow(const database::Statement& row) const override;
};

}  // namespace crm::repositories
