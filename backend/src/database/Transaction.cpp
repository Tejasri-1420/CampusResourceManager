// backend/src/database/Transaction.cpp
#include "database/Transaction.hpp"

#include "database/Database.hpp"

namespace crm::database {

Transaction::Transaction(Database& db) : db_(db), lock_(db.lock()) {
    // Member initialisation order follows the DECLARATION order in the class
    // (db_, lock_, savepoint_, committed_), so lock_ is held before we start.
    savepoint_ = "crm_sp_" + std::to_string(++db_.savepointDepth_);
    try {
        db_.execute("SAVEPOINT " + savepoint_ + ";");
    } catch (...) {
        --db_.savepointDepth_;  // the destructor won't run if we throw from here
        throw;
    }
}

void Transaction::commit() {
    db_.execute("RELEASE " + savepoint_ + ";");
    committed_ = true;
}

Transaction::~Transaction() {
    if (!committed_) {
        // A destructor must not throw: it may be running BECAUSE another
        // exception is already on its way out. So any rollback error is ignored.
        try {
            db_.execute("ROLLBACK TO " + savepoint_ + ";");
            db_.execute("RELEASE " + savepoint_ + ";");
        } catch (...) {
        }
    }
    --db_.savepointDepth_;
}

}  // namespace crm::database
