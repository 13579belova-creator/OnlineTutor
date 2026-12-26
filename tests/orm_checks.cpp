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
    execute(db, "CREATE TABLE users(id INTEGER PRIMARY KEY, role TEXT NOT NULL, name TEXT NOT "
                "NULL, grade INTEGER)");
    execute(db, "INSERT INTO users VALUES(1,'student','test',NULL)");
    execute(db, "CREATE TABLE sessions(token_hash TEXT PRIMARY KEY, user INTEGER NOT NULL, expires "
                "INTEGER NOT NULL)");
    orm.createSession("test-token", 1, 1000);
    check(orm.userForSession("test-token", 29799) == 1, "Сеанс действует до истечения срока");
    check(orm.userForSession("test-token", 29800) == 0, "Сеанс истекает точно на границе");
    orm.deleteSession("test-token");
    check(orm.userForSession("test-token", 1000) == 0, "Выход отзывает сеанс через ORM");
    execute(db, "CREATE TABLE leads(id INTEGER PRIMARY KEY, status TEXT NOT NULL)");
    execute(db, "INSERT INTO leads VALUES(1,'new')");
    execute(db, "CREATE TABLE trial_lessons(id INTEGER PRIMARY KEY, status TEXT NOT NULL)");
    execute(db, "INSERT INTO trial_lessons VALUES(1,'scheduled')");
    execute(db, "CREATE TABLE student_tutor_links(student INTEGER NOT NULL, tutor INTEGER NOT "
                "NULL, PRIMARY KEY(student,tutor))");
    check(orm.userRole(1) == "student", "ORM читает объект пользователя");
    orm.attachStudent(1, 2);
    orm.attachStudent(1, 2);
    sqlite3_stmt* link = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT count(*) FROM student_tutor_links", -1, &link, nullptr) !=
        SQLITE_OK)
        throw std::runtime_error("Cannot check student tutor link");
    const bool insertedOnce = sqlite3_step(link) == SQLITE_ROW && sqlite3_column_int(link, 0) == 1;
    sqlite3_finalize(link);
    check(insertedOnce, "ORM не создаёт дубликат связи");
    orm.detachStudent(1, 2);
    orm.detachStudent(1, 2);
    if (sqlite3_prepare_v2(db, "SELECT count(*) FROM student_tutor_links", -1, &link, nullptr) !=
        SQLITE_OK)
        throw std::runtime_error("Cannot check student tutor link");
    const bool removed = sqlite3_step(link) == SQLITE_ROW && sqlite3_column_int(link, 0) == 0;
    sqlite3_finalize(link);
    check(removed, "ORM удаляет связь и допускает повторное удаление");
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
