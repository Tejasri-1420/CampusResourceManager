// backend/include/repositories/Repository.hpp
//
// Repository<Entity, Key> - a CLASS TEMPLATE that is also an ABSTRACT BASE
// CLASS. It holds every piece of data-access code that is the same for all
// tables (find by id, list all, count, delete, paging), written ONCE.
//
// A concrete repository (EquipmentRepository, LabRepository, ...) only
// says what is different about its table:
//   tableName()     -> "equipment"
//   selectColumns() -> "id, asset_tag, name, ..."
//   mapRow()        -> turn one result row into an Equipment object
//   insert()/update()
//
// This is the "template method" design pattern: the base class's
// non-virtual functions (findById, findAll, getById, findPage, ...) call the
// derived class's virtual functions to fill in the details.
//
// Templates + inheritance:   class EquipmentRepository : public Repository<models::Equipment>
// Default template argument: Key = long long
// Static member per type:    Repository<Lab>::queriesExecuted() and
//                            Repository<Booking>::queriesExecuted() are separate counters.
#pragma once

#include <atomic>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "database/Database.hpp"
#include "database/Statement.hpp"
#include "exceptions/AppException.hpp"
#include "models/DateTime.hpp"
#include "repositories/Page.hpp"

namespace crm::repositories {

// ---- OVERLOADED FUNCTION TEMPLATES that read the id of an entity, whether it
// is stored by value (Equipment) or through a smart pointer (unique_ptr<User>).
// The first one only exists for types that HAVE an id() member: if
// `entity.id()` doesn't compile, the trailing `decltype` makes the compiler
// silently drop this candidate ("SFINAE" - substitution failure is not an error).
template <typename T>
auto entityId(const T& entity) -> decltype(entity.id()) {
    return entity.id();
}

template <typename T>
long long entityId(const std::unique_ptr<T>& entity) {
    return entity->id();
}

namespace detail {
// Small helpers used by every repository when binding values.
inline std::optional<std::string> nonEmpty(const std::string& text) {
    return text.empty() ? std::nullopt : std::optional<std::string>(text);
}
inline std::optional<std::string> toText(const std::optional<models::DateTime>& value) {
    return value ? std::optional<std::string>(value->toString()) : std::nullopt;
}
}  // namespace detail

template <typename Entity, typename Key = long long>
class Repository {
public:
    using EntityType = Entity;
    using KeyType = Key;

    explicit Repository(database::Database& db) : db_(db) {}
    virtual ~Repository() = default;

    Repository(const Repository&) = delete;
    Repository& operator=(const Repository&) = delete;

    // ---- must be provided by each concrete repository (pure virtual)
    virtual Key insert(Entity& entity) = 0;        // also gives `entity` its new id
    virtual void update(const Entity& entity) = 0;  // throws NotFoundException if missing

    // ---- shared implementations
    std::optional<Entity> findById(Key id) const {
        auto guard = db_.lock();  // declared first, so destroyed LAST (after the statement)
        database::Statement statement =
            prepare(selectSql() + " WHERE id = ?");
        statement.bind(1, id);
        if (!statement.step()) return std::nullopt;
        return mapRow(statement);
    }

    // Like findById, but a missing row is an error (HTTP 404).
    Entity getById(Key id) const {
        std::optional<Entity> found = findById(id);
        if (!found) {
            throw exceptions::NotFoundException(std::string(entityLabel()) + " #" +
                                                std::to_string(id) + " was not found");
        }
        return std::move(*found);
    }

    std::vector<Entity> findAll() const {
        auto guard = db_.lock();
        database::Statement statement = prepare(selectSql() + " ORDER BY id");
        return collect(statement);
    }

    // Every row in a std::map keyed by id, for fast lookups such as
    // "which lab name belongs to lab_id 3?" (O(log n) per lookup).
    std::map<Key, Entity> findAllById() const {
        std::map<Key, Entity> byId;
        for (Entity& entity : findAll()) {
            const Key id = static_cast<Key>(entityId(entity));
            byId.emplace(id, std::move(entity));
        }
        return byId;
    }

    // MEMBER FUNCTION TEMPLATE with a non-type parameter and a default:
    //   repository.findPage(2)      -> Page<Entity, 20>
    //   repository.findPage<5>(2)   -> Page<Entity, 5>
    template <std::size_t PageSize = 20>
    Page<Entity, PageSize> findPage(std::size_t pageNumber) const {
        if (pageNumber == 0) throw exceptions::ValidationException("Page numbers start at 1");
        auto guard = db_.lock();
        Page<Entity, PageSize> page;
        page.pageNumber = pageNumber;
        page.totalItems = count();
        database::Statement statement = prepare(selectSql() + " ORDER BY id LIMIT ? OFFSET ?");
        statement.bindAll(static_cast<long long>(PageSize),
                          static_cast<long long>((pageNumber - 1) * PageSize));
        page.items = collect(statement);
        return page;
    }

    std::size_t count() const {
        auto guard = db_.lock();
        database::Statement statement =
            prepare(std::string("SELECT COUNT(*) FROM ") + tableName());
        statement.step();
        return static_cast<std::size_t>(statement.columnInt64(0));
    }

    // Returns false if there was no such row. Throws
    // ConstraintViolationException if other rows still refer to it.
    bool remove(Key id) {
        auto guard = db_.lock();
        database::Statement statement =
            prepare(std::string("DELETE FROM ") + tableName() + " WHERE id = ?");
        statement.bind(1, id);
        statement.run();
        return db_.changes() > 0;
    }

    // STATIC member of a class template: each Repository<X> has its own.
    static std::size_t queriesExecuted() noexcept { return queriesExecuted_.load(); }

protected:
    // Table and column names are fixed strings written by us - never user
    // input - so building SQL text from them is safe. VALUES always use `?`.
    virtual const char* tableName() const noexcept = 0;
    virtual const char* selectColumns() const noexcept = 0;
    virtual const char* entityLabel() const noexcept = 0;  // "Equipment", for messages
    virtual Entity mapRow(const database::Statement& row) const = 0;

    std::string selectSql() const {
        return std::string("SELECT ") + selectColumns() + " FROM " + tableName();
    }

    database::Statement prepare(const std::string& sql) const {
        ++queriesExecuted_;
        return db_.prepare(sql);
    }

    std::vector<Entity> collect(database::Statement& statement) const {
        std::vector<Entity> rows;
        while (statement.step()) rows.push_back(mapRow(statement));
        return rows;
    }

    // Call after an UPDATE: no changed row means the id didn't exist.
    void requireChanged(Key id) const {
        if (db_.changes() == 0) {
            throw exceptions::NotFoundException(std::string(entityLabel()) + " #" +
                                                std::to_string(id) + " was not found");
        }
    }

    database::Database& db_;

private:
    inline static std::atomic<std::size_t> queriesExecuted_{0};
};

// =============================================================================
// AppendOnlyRepository - PROTECTED INHERITANCE.
//
// The audit trail may only grow. Inheriting `protected`ly from Repository
// makes ALL of Repository's public functions protected here, so outside
// code cannot call update() or remove() on an audit repository - the
// compiler rejects it. We then re-publish ONLY the safe functions with
// `using`. (Classes derived from this one can still use the protected
// helpers, which private inheritance would not allow.)
// =============================================================================
template <typename Entity, typename Key = long long>
class AppendOnlyRepository : protected Repository<Entity, Key> {
    using Base = Repository<Entity, Key>;

public:
    using Base::Base;  // inherit the constructor
    using Base::count;
    using Base::findAll;
    using Base::findById;
    using Base::findPage;
    using Base::getById;
    using Base::queriesExecuted;

    // `this->insert` (not `Base::insert`): a qualified call would switch off
    // virtual dispatch and try to call the pure virtual function itself.
    Key append(Entity& entity) { return this->insert(entity); }
};

}  // namespace crm::repositories
