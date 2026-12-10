// backend/include/routes/JsonMappers.hpp
//
// C++ objects -> JSON for the browser. Only fields that are safe to show are
// copied: a User has no password hash, so it can't leak by accident.
#pragma once

#include <crow.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/ApplicationContext.hpp"
#include "models/Booking.hpp"
#include "models/Equipment.hpp"
#include "models/Lab.hpp"
#include "models/MaintenanceRequest.hpp"
#include "models/Notification.hpp"
#include "models/User.hpp"

namespace crm::routes {

// id -> display name tables, loaded once per request, so a booking can show
// "Asha Raman booked Arduino Uno Kit" instead of "user 6 booked item 4".
struct NameLookup {
    std::map<long long, std::string> users;
    std::map<long long, std::string> labs;       // "CSL-102 Networks Lab"
    std::map<long long, std::string> equipment;  // "Digital Oscilloscope"

    static NameLookup load(core::ApplicationContext& context);
    // "" when the id is missing or unknown.
    static std::string find(const std::map<long long, std::string>& table, std::optional<long long> id);
};

// FUNCTION TEMPLATE: turns any container into a JSON array, using whatever
// conversion function (usually a lambda) is passed in.
template <typename Container, typename ToJson>
crow::json::wvalue jsonList(const Container& items, ToJson toJson) {
    std::vector<crow::json::wvalue> list;
    list.reserve(items.size());
    for (const auto& item : items) list.push_back(toJson(item));
    return crow::json::wvalue(std::move(list));
}

crow::json::wvalue userJson(const models::User& user);
crow::json::wvalue usersJson(const std::vector<std::unique_ptr<models::User>>& users);

// userJson + permissions + dashboard widgets + booking limit. The values
// come from VIRTUAL functions, so each role gets its own (runtime polymorphism).
crow::json::wvalue profileJson(const models::User& user);

// unitsInUse: units held by approved bookings right now (for effectiveStatus).
crow::json::wvalue equipmentJson(const models::Equipment& item, int unitsInUse, const NameLookup& names);
crow::json::wvalue labJson(const models::Lab& lab);
crow::json::wvalue bookingJson(const models::Booking& booking, const NameLookup& names);
crow::json::wvalue maintenanceJson(const models::MaintenanceRequest& ticket, const NameLookup& names);
crow::json::wvalue notificationJson(const models::Notification& notification);

}  // namespace crm::routes
