#include "Server.hpp"

#include <crow.h>

#include <fstream>
#include <iostream>
#include <sstream>

namespace labops {

// ============================================================================
// Turning our objects into JSON. The same name toJson is used for every type:
// function overloading (Unit II). The compiler picks the right one.
// ============================================================================
static crow::json::wvalue toJson(const User& u) {
    crow::json::wvalue j;
    j["id"] = u.id();
    j["name"] = u.name();
    j["email"] = u.email();
    j["role"] = roleToString(u.role());
    j["title"] = u.title();
    j["canApprove"] = u.canApprove();
    j["canRepair"] = u.canRepair();
    j["canManage"] = u.canManage();
    return j;
}

static crow::json::wvalue toJson(const Resource& r) {
    crow::json::wvalue j;
    j["id"] = r.id();
    j["kind"] = r.kind();
    j["code"] = r.code();
    j["name"] = r.name();
    j["location"] = r.location();
    j["units"] = r.units();
    j["status"] = statusToString(r.status());
    j["description"] = r.describe();
    return j;
}

static crow::json::wvalue toJson(const Booking& b) {
    crow::json::wvalue j;
    j["id"] = b.id;
    j["user"] = b.userName;
    j["resource"] = b.resourceName;
    j["quantity"] = b.quantity;
    j["start"] = b.start.toString();
    j["end"] = b.end.toString();
    j["purpose"] = b.purpose;
    j["status"] = bookingStatusToString(b.status);
    j["note"] = b.note;
    j["finished"] = b.end < DateTime::now();
    return j;
}

static crow::json::wvalue toJson(const Ticket& t) {
    crow::json::wvalue j;
    j["id"] = t.id;
    j["resource"] = t.resourceName;
    j["reporter"] = t.reporterName;
    j["technician"] = t.technicianName;
    j["technicianId"] = t.technicianId;
    j["priority"] = priorityToString(t.priority);
    j["status"] = ticketStatusToString(t.status);
    j["problem"] = t.problem;
    j["resolution"] = t.resolution;
    j["reportedAt"] = t.reportedAt.toString();
    return j;
}

// For lists of shared pointers (users, resources): look through the pointer.
template <typename T>
crow::json::wvalue toJson(const std::shared_ptr<T>& item) {
    return toJson(*item);
}

// Function template (Unit IV): turns a vector of anything above into a JSON list.
template <typename T>
crow::json::wvalue toJsonList(const std::vector<T>& items) {
    crow::json::wvalue::list list;
    for (const T& item : items) list.push_back(toJson(item));
    return crow::json::wvalue(list);
}

// ============================================================================
// Small helpers for requests and replies
// ============================================================================
static crow::response jsonReply(int status, const crow::json::wvalue& body) {
    crow::response res(status, body.dump());
    res.set_header("Content-Type", "application/json");
    return res;
}

static crow::response errorReply(int status, const std::string& message) {
    crow::json::wvalue body;
    body["error"] = message;
    return jsonReply(status, body);
}

// Runs a request handler and turns any exception into an error reply, so a
// mistake in one request never stops the server.
template <typename Handler>
crow::response handle(Handler handler) {
    try {
        return handler();
    } catch (const AppError& e) {  // our own errors already know their status code
        return errorReply(e.httpStatus(), e.what());
    } catch (const std::exception& e) {
        std::cerr << "Unexpected error: " << e.what() << "\n";
        return errorReply(500, "Something went wrong on the server");
    }
}

static crow::json::rvalue readBody(const crow::request& req) {
    crow::json::rvalue body = crow::json::load(req.body);
    if (!body || body.t() != crow::json::type::Object) throw ValidationError("The request must be a JSON object");
    return body;
}

static std::string textField(const crow::json::rvalue& body, const char* key) {
    if (!body.has(key) || body[key].t() != crow::json::type::String) {
        throw ValidationError(std::string(key) + " is required");
    }
    return body[key].s();
}

static int numberField(const crow::json::rvalue& body, const char* key) {
    if (!body.has(key) || body[key].t() != crow::json::type::Number) {
        throw ValidationError(std::string(key) + " must be a number");
    }
    return static_cast<int>(body[key].i());
}

// The session token is in the "session" cookie: "Cookie: a=1; session=abc123"
static std::string sessionToken(const crow::request& req) {
    std::istringstream cookies(req.get_header_value("Cookie"));
    std::string part;
    while (std::getline(cookies, part, ';')) {
        size_t start = part.find_first_not_of(' ');
        if (start != std::string::npos && part.compare(start, 8, "session=") == 0) return part.substr(start + 8);
    }
    return "";
}

static std::string contentType(const std::string& path) {
    auto endsWith = [&](const std::string& ext) {
        return path.size() >= ext.size() && path.compare(path.size() - ext.size(), ext.size(), ext) == 0;
    };
    if (endsWith(".html")) return "text/html; charset=utf-8";
    if (endsWith(".css")) return "text/css";
    if (endsWith(".js")) return "text/javascript";
    if (endsWith(".svg")) return "image/svg+xml";
    if (endsWith(".png")) return "image/png";
    return "application/octet-stream";
}

static crow::response sendFile(const std::string& folder, const std::string& path) {
    if (path.find("..") != std::string::npos) return crow::response(404);  // stay inside the folder
    std::ifstream file(folder + "/" + path, std::ios::binary);
    if (!file) return crow::response(404, "Page not found");
    std::stringstream content;
    content << file.rdbuf();
    crow::response res(200, content.str());
    res.set_header("Content-Type", contentType(path));
    return res;
}

// ============================================================================
// The routes
// ============================================================================
void runServer(LabOps& app, const std::string& frontendFolder, int port) {
    crow::SimpleApp server;
    server.loglevel(crow::LogLevel::Warning);

    // Looks up who is logged in; throws LoginError (401) if nobody is.
    auto currentUser = [&app](const crow::request& req) { return app.auth.userForToken(sessionToken(req)); };

    auto loginReply = [&app](const std::string& email, const std::string& password) {
        std::string token = app.auth.login(email, password);
        crow::response res = jsonReply(200, toJson(*app.auth.userForToken(token)));
        // HttpOnly: page scripts can't read it. SameSite=Strict: other sites can't send it.
        res.set_header("Set-Cookie", "session=" + token + "; Path=/; HttpOnly; SameSite=Strict");
        return res;
    };

    // ---- Accounts --------------------------------------------------------
    CROW_ROUTE(server, "/api/login").methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
        return handle([&] {
            auto body = readBody(req);
            return loginReply(textField(body, "email"), textField(body, "password"));
        });
    });

    CROW_ROUTE(server, "/api/register").methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
        return handle([&] {
            auto body = readBody(req);
            std::string email = textField(body, "email"), password = textField(body, "password");
            app.auth.registerStudent(textField(body, "name"), email, password);
            return loginReply(email, password);
        });
    });

    CROW_ROUTE(server, "/api/logout").methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
        app.auth.logout(sessionToken(req));
        crow::response res(204);
        res.set_header("Set-Cookie", "session=; Path=/; Max-Age=0");
        return res;
    });

    CROW_ROUTE(server, "/api/me")([&](const crow::request& req) {
        return handle([&] { return jsonReply(200, toJson(*currentUser(req))); });
    });

    CROW_ROUTE(server, "/api/users").methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)(
        [&](const crow::request& req) {
            return handle([&] {
                auto user = currentUser(req);
                if (req.method == crow::HTTPMethod::Get) return jsonReply(200, toJsonList(app.auth.listUsers(*user)));
                auto body = readBody(req);
                auto created = app.auth.createUser(*user, textField(body, "name"), textField(body, "email"),
                                                   textField(body, "password"), roleFromString(textField(body, "role")));
                return jsonReply(201, toJson(*created));
            });
        });

    // ---- Dashboard and reports ---------------------------------------------
    CROW_ROUTE(server, "/api/summary")([&](const crow::request& req) {
        return handle([&] {
            currentUser(req);
            crow::json::wvalue j;
            for (const auto& item : app.reports.summary()) j[item.first] = item.second;
            return jsonReply(200, j);
        });
    });

    CROW_ROUTE(server, "/api/reports/<string>")([&](const crow::request& req, const std::string& name) {
        return handle([&] {
            ReportFile report = app.reports.exportReport(*currentUser(req), name);
            crow::response res(200, report.content);
            res.set_header("Content-Type", "text/plain; charset=utf-8");
            res.set_header("Content-Disposition", "attachment; filename=\"" + report.fileName + "\"");
            return res;
        });
    });

    // ---- Equipment and labs --------------------------------------------------
    CROW_ROUTE(server, "/api/resources").methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)(
        [&](const crow::request& req) {
            return handle([&] {
                auto user = currentUser(req);
                if (req.method == crow::HTTPMethod::Get) return jsonReply(200, toJsonList(app.inventory.list()));

                auto body = readBody(req);
                std::string kind = textField(body, "kind");
                std::string code = textField(body, "code"), name = textField(body, "name");
                std::string location = textField(body, "location");
                if (kind == "LAB") {
                    Lab lab(0, code, name, location, numberField(body, "seats"), Status::Available);
                    return jsonReply(201, toJson(*app.inventory.add(*user, lab)));
                }
                Equipment item(0, code, name, location, numberField(body, "units"), Status::Available,
                               textField(body, "category"));
                return jsonReply(201, toJson(*app.inventory.add(*user, item)));
            });
        });

    // ---- Bookings ----------------------------------------------------------
    CROW_ROUTE(server, "/api/bookings").methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)(
        [&](const crow::request& req) {
            return handle([&] {
                auto user = currentUser(req);
                if (req.method == crow::HTTPMethod::Get) return jsonReply(200, toJsonList(app.booking.myBookings(*user)));

                auto body = readBody(req);
                Booking b = app.booking.create(*user, numberField(body, "resourceId"), numberField(body, "quantity"),
                                               DateTime::parse(textField(body, "start")),
                                               DateTime::parse(textField(body, "end")), textField(body, "purpose"));
                return jsonReply(201, toJson(b));
            });
        });

    CROW_ROUTE(server, "/api/bookings/pending")([&](const crow::request& req) {
        return handle([&] { return jsonReply(200, toJsonList(app.booking.waitingForApproval(*currentUser(req)))); });
    });

    CROW_ROUTE(server, "/api/bookings/<int>/<string>")
        .methods(crow::HTTPMethod::Post)([&](const crow::request& req, int id, const std::string& action) {
            return handle([&] {
                auto user = currentUser(req);
                if (action == "approve") return jsonReply(200, toJson(app.booking.approve(*user, id)));
                if (action == "cancel") return jsonReply(200, toJson(app.booking.cancel(*user, id)));
                if (action == "reject") {
                    return jsonReply(200, toJson(app.booking.reject(*user, id, textField(readBody(req), "reason"))));
                }
                throw NotFoundError("Unknown action: " + action);
            });
        });

    // ---- Repair tickets ------------------------------------------------------
    CROW_ROUTE(server, "/api/tickets").methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
        return handle([&] {
            auto body = readBody(req);
            Ticket t = app.maintenance.report(*currentUser(req), numberField(body, "resourceId"),
                                              priorityFromString(textField(body, "priority")),
                                              textField(body, "problem"));
            return jsonReply(201, toJson(t));
        });
    });

    CROW_ROUTE(server, "/api/tickets/mine")([&](const crow::request& req) {
        return handle([&] { return jsonReply(200, toJsonList(app.maintenance.myReports(*currentUser(req)))); });
    });

    CROW_ROUTE(server, "/api/tickets/queue")([&](const crow::request& req) {
        return handle([&] { return jsonReply(200, toJsonList(app.maintenance.queue(*currentUser(req)))); });
    });

    CROW_ROUTE(server, "/api/tickets/next").methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
        return handle([&] { return jsonReply(200, toJson(app.maintenance.takeNext(*currentUser(req)))); });
    });

    CROW_ROUTE(server, "/api/tickets/<int>/<string>")
        .methods(crow::HTTPMethod::Post)([&](const crow::request& req, int id, const std::string& action) {
            return handle([&] {
                auto user = currentUser(req);
                if (action == "accept") return jsonReply(200, toJson(app.maintenance.accept(*user, id)));
                if (action == "escalate") return jsonReply(200, toJson(app.maintenance.escalate(*user, id)));
                if (action == "resolve") {
                    auto body = readBody(req);
                    bool repaired = body.has("repaired") && body["repaired"].t() == crow::json::type::True;
                    return jsonReply(200, toJson(app.maintenance.resolve(*user, id, repaired, textField(body, "workDone"))));
                }
                throw NotFoundError("Unknown action: " + action);
            });
        });

    // ---- The website (HTML, CSS and JavaScript files) -------------------------
    CROW_ROUTE(server, "/")([frontendFolder] { return sendFile(frontendFolder, "index.html"); });
    CROW_ROUTE(server, "/<path>")([frontendFolder](const std::string& path) { return sendFile(frontendFolder, path); });

    server.port(static_cast<uint16_t>(port)).multithreaded().run();
}

}  // namespace labops
