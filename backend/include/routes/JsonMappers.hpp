// backend/include/routes/JsonMappers.hpp
//
// C++ objects -> JSON for the browser. Only fields that are safe to show are
// copied: a User has no password hash, so it can't leak by accident.
#pragma once

#include <crow.h>

#include <memory>
#include <vector>

#include "models/User.hpp"

namespace crm::routes {

crow::json::wvalue userJson(const models::User& user);
crow::json::wvalue usersJson(const std::vector<std::unique_ptr<models::User>>& users);

// userJson + permissions + dashboard widgets + booking limit. The values
// come from VIRTUAL functions, so each role gets its own (runtime polymorphism).
crow::json::wvalue profileJson(const models::User& user);

}  // namespace crm::routes
