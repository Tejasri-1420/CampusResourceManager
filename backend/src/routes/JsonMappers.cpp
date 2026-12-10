// backend/src/routes/JsonMappers.cpp
#include "routes/JsonMappers.hpp"

#include <cstdint>

#include "models/UserFactory.hpp"

namespace crm::routes {

crow::json::wvalue userJson(const models::User& user) {
    const models::UserData data = models::toUserData(user);  // dynamic_cast inside
    crow::json::wvalue json;
    json["id"] = static_cast<std::int64_t>(data.id);
    json["fullName"] = data.fullName;
    json["email"] = data.email;
    json["role"] = models::toString(data.role);
    json["department"] = data.department;
    json["active"] = data.active;
    switch (data.role) {
        case models::Role::Student:
            json["rollNumber"] = data.rollNumber;
            json["yearOfStudy"] = data.yearOfStudy;
            break;
        case models::Role::Faculty:
            json["designation"] = data.designation;
            break;
        case models::Role::Technician:
            json["specialization"] = data.specialization;
            break;
        case models::Role::Admin:
            break;
    }
    return json;
}

crow::json::wvalue usersJson(const std::vector<std::unique_ptr<models::User>>& users) {
    std::vector<crow::json::wvalue> items;
    items.reserve(users.size());
    for (const auto& user : users) items.push_back(userJson(*user));
    return crow::json::wvalue(std::move(items));
}

crow::json::wvalue profileJson(const models::User& user) {
    crow::json::wvalue json;
    json["user"] = userJson(user);

    std::vector<crow::json::wvalue> permissions;
    for (models::Permission permission : user.permissions()) {
        permissions.emplace_back(models::toString(permission));
    }
    json["permissions"] = std::move(permissions);

    std::vector<crow::json::wvalue> widgets;
    for (const std::string& widget : user.dashboardWidgets()) widgets.emplace_back(widget);
    json["dashboardWidgets"] = std::move(widgets);

    json["maxActiveBookings"] = user.maxActiveBookings();
    return json;
}

}  // namespace crm::routes
