// backend/include/database/Transaction.hpp
//
// RAII transaction: "all of these changes, or none of them".
//
//   {
//       Transaction tx(db);       // begins, and locks the connection
//       ...several inserts/updates...
//       tx.commit();              // makes them permanent
//   }                             // if commit() was NOT reached (e.g. an
//                                 // exception), the destructor rolls back
//
// Booking approval uses this: check for conflicts + update status must
// happen together, so no other request can sneak in between.
//
// Implemented with SQLite SAVEPOINTs, so transactions can be NESTED: an
// inner one that rolls back only undoes its own part.
#pragma once

#include <mutex>
#include <string>

namespace crm::database {

class Database;

class Transaction {
public:
    explicit Transaction(Database& db);
    ~Transaction();  // rolls back unless commit() succeeded; never throws

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit();
    bool isCommitted() const noexcept { return committed_; }

private:
    Database& db_;
    std::unique_lock<std::recursive_mutex> lock_;  // held for the whole transaction
    std::string savepoint_;
    bool committed_ = false;
};

}  // namespace crm::database
