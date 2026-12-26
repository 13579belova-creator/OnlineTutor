#pragma once
#include "sqlite3.h"
#include <string>
#include <stdexcept>

class Query {
    sqlite3_stmt* statement = nullptr;

  public:
    Query(sqlite3* db, const char* sql) {
        int rc = sqlite3_prepare_v2(db, sql, -1, &statement, nullptr);
        if (rc != SQLITE_OK)
            throw std::runtime_error(sqlite3_errmsg(db));
    }
    Query(const Query&) = delete;
    Query& operator=(const Query&) = delete;
    ~Query() { sqlite3_finalize(statement); }

    void bind(int index, int value) {
        if (sqlite3_bind_int(statement, index, value) != SQLITE_OK)
            throw std::runtime_error("bind int");
    }
    void bind(int index, const std::string& value) {
        if (sqlite3_bind_text(statement, index, value.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
            throw std::runtime_error("bind text");
    }
    int size() const { return sqlite3_column_count(statement); }
    bool next() {
        int rc = sqlite3_step(statement);
        if (rc == SQLITE_ROW)
            return true;
        if (rc == SQLITE_DONE)
            return false;
        throw std::runtime_error(sqlite3_errstr(rc));
    }
    std::string text(int column) const {
        auto value = sqlite3_column_text(statement, column);
        if (!value)
            return "";
        return reinterpret_cast<const char*>(value);
    }
};
