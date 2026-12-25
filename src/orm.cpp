#include "orm.hpp"
#include "school.hpp"
#include "sqlite_orm/sqlite_orm.h"

#include <stdexcept>

namespace {
struct UserRecord {
    int id;
    std::string role;
};

struct LeadRecord {
    int id;
    std::string status;
};

auto makeUserStorage(const char* filename) {
    using namespace sqlite_orm;
    return make_storage(filename,
                        make_table("users", make_column("id", &UserRecord::id, primary_key()),
                                   make_column("role", &UserRecord::role)),
                        make_table("leads", make_column("id", &LeadRecord::id, primary_key()),
                                   make_column("status", &LeadRecord::status)));
}

using UserStorage = decltype(makeUserStorage(""));

// sqlite_orm keeps its connection handle protected; expose a scoped reference so
// existing prepared SQL and ORM queries participate in the same transaction.
struct SharedUserStorage : UserStorage {
    explicit SharedUserStorage(const char* filename) : UserStorage(makeUserStorage(filename)) {}
    using UserStorage::get_connection;
};
} // namespace

struct Orm::Impl {
    explicit Impl(const char* filename) : storage(filename), connection(storage.get_connection()) {}
    SharedUserStorage storage;
    sqlite_orm::internal::connection_ref connection;
};

Orm::Orm(const char* filename) : impl(std::make_unique<Impl>(filename)) {}
Orm::~Orm() = default;

sqlite3* Orm::connection() const { return impl->connection.get(); }

std::string Orm::userRole(int id) {
    auto user = impl->storage.get_pointer<UserRecord>(id);
    if (!user)
        throw Problem{404, "Запись не найдена."};
    return user->role;
}

void Orm::setLeadStatus(int id, LeadStatus status) {
    if (status == LeadStatus::Unknown)
        throw std::invalid_argument("Invalid lead status");
    using namespace sqlite_orm;
    impl->storage.update_all(set(c(&LeadRecord::status) = std::string(leadStatusToString(status))),
                             where(c(&LeadRecord::id) == id));
}
