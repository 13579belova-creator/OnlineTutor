#include "orm.hpp"
#include "school.hpp"
#include "sqlite3.h"

#include <iostream>
#include <stdexcept>

namespace {
void execute(sqlite3* db, const char* sql) {
    if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(db));
}
void check(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
    std::cout << "OK  " << message << std::endl;
}
} // namespace
int runOrmTests() {
    Orm orm(":memory:");
    sqlite3* db = orm.connection();
    execute(db, "CREATE TABLE users(id INTEGER PRIMARY KEY, role TEXT NOT NULL)");
    execute(db, "INSERT INTO users VALUES(1,'student')");
    execute(db, "CREATE TABLE leads(id INTEGER PRIMARY KEY, status TEXT NOT NULL)");
    execute(db, "INSERT INTO leads VALUES(1,'new')");
    execute(db, "CREATE TABLE trial_lessons(id INTEGER PRIMARY KEY, status TEXT NOT NULL)");
    execute(db, "INSERT INTO trial_lessons VALUES(1,'scheduled')");
    check(orm.userRole(1) == "student", "ORM читает объект пользователя");
    execute(db, "BEGIN IMMEDIATE");
    execute(db, "UPDATE users SET role='admin' WHERE id=1");
    check(orm.userRole(1) == "admin", "ORM и SQL видят одну транзакцию");
    orm.setLeadStatus(1, LeadStatus::Confirmed);
    orm.setTrialStatus(1, LessonStatus::Cancelled);
    execute(db, "ROLLBACK");
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(
            db,
            "SELECT l.status,t.status FROM leads l JOIN trial_lessons t ON t.id=l.id WHERE l.id=1",
            -1, &statement, nullptr) != SQLITE_OK)
        throw std::runtime_error("Cannot check lead status");
    const bool rolledBack =
        sqlite3_step(statement) == SQLITE_ROW &&
        std::string(reinterpret_cast<const char*>(sqlite3_column_text(statement, 0))) == "new" &&
        std::string(reinterpret_cast<const char*>(sqlite3_column_text(statement, 1))) ==
            "scheduled";
    sqlite3_finalize(statement);
    check(rolledBack, "ORM запись откатывается вместе с SQL");
    check(orm.userRole(1) == "student", "ORM видит результат отката");
    bool missing = false;
    try {
        orm.userRole(2);
    } catch (const Problem& p) {
        missing = p.code == 404;
    }
    check(missing, "ORM сообщает об отсутствующем пользователе");
    return 0;
}
