// backend/include/models/PersistentEntity.hpp
//
// Every object that is saved as a database row has an id. Instead of
// repeating the same id_ field and functions in eight classes, they all
// inherit them from this small base class.
//
//   id == 0  -> a new object, not yet saved ("transient")
//   id  > 0  -> the primary key of its database row
//
// Hierarchy example (multilevel inheritance):
//   PersistentEntity -> User -> Student
#pragma once

namespace crm::models {

class PersistentEntity {
public:
    long long id() const noexcept { return id_; }
    bool isPersisted() const noexcept { return id_ > 0; }

    // Called once by a repository right after INSERT gives the row its id.
    // Throws std::logic_error if the object already has an id.
    void assignId(long long newId);

protected:
    // Protected constructor and destructor: PersistentEntity only exists as
    // part of a derived object. The destructor is protected and NON-virtual
    // on purpose - nobody may `delete` an object through a
    // PersistentEntity*, so no virtual dispatch is needed here.
    explicit PersistentEntity(long long id = 0);  // throws ValidationException if id < 0
    PersistentEntity(const PersistentEntity&) = default;
    PersistentEntity& operator=(const PersistentEntity&) = default;
    ~PersistentEntity() = default;

private:
    long long id_ = 0;
};

}  // namespace crm::models
