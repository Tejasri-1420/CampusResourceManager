// backend/src/repositories/SessionRepository.cpp
#include "repositories/SessionRepository.hpp"

namespace crm::repositories {

using models::DateTime;
using models::Session;

Session SessionRepository::mapRow(const database::Statement& row) const {
    return Session(row.columnInt64(0), row.columnInt64(1), row.columnText(2),
                   DateTime::parse(row.columnText(3)), DateTime::parse(row.columnText(4)));
}

long long SessionRepository::insert(Session& session) {
    auto guard = db_.lock();
    database::Statement statement = prepare(
        "INSERT INTO sessions (user_id, token_hash, created_at, expires_at) VALUES (?, ?, ?, ?)");
    statement.bindAll(session.userId(), session.tokenHash(), session.createdAt().toString(),
                      session.expiresAt().toString());
    statement.run();
    const long long id = db_.lastInsertId();
    session.assignId(id);
    return id;
}

void SessionRepository::update(const Session& session) {
    auto guard = db_.lock();
    database::Statement statement = prepare("UPDATE sessions SET expires_at = ? WHERE id = ?");
    statement.bindAll(session.expiresAt().toString(), session.id());
    statement.run();
    requireChanged(session.id());
}

std::optional<Session> SessionRepository::findByTokenHash(const std::string& tokenHash) const {
    auto guard = db_.lock();
    database::Statement statement = prepare(selectSql() + " WHERE token_hash = ?");
    statement.bind(1, tokenHash);
    if (!statement.step()) return std::nullopt;
    return mapRow(statement);
}

bool SessionRepository::removeByTokenHash(const std::string& tokenHash) {
    auto guard = db_.lock();
    database::Statement statement = prepare("DELETE FROM sessions WHERE token_hash = ?");
    statement.bind(1, tokenHash);
    statement.run();
    return db_.changes() > 0;
}

int SessionRepository::removeForUser(long long userId) {
    auto guard = db_.lock();
    database::Statement statement = prepare("DELETE FROM sessions WHERE user_id = ?");
    statement.bind(1, userId);
    statement.run();
    return db_.changes();
}

int SessionRepository::removeExpired(const DateTime& now) {
    auto guard = db_.lock();
    database::Statement statement = prepare("DELETE FROM sessions WHERE expires_at <= ?");
    statement.bind(1, now.toString());
    statement.run();
    return db_.changes();
}

}  // namespace crm::repositories
