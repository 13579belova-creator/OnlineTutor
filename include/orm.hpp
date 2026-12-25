#pragma once

#include "states.hpp"
#include <memory>
#include <string>

struct sqlite3;

// Owns the ORM storage and its SQLite connection for the entire School lifetime.
class Orm {
  public:
    explicit Orm(const char* filename);
    ~Orm();
    Orm(const Orm&) = delete;
    Orm& operator=(const Orm&) = delete;

    sqlite3* connection() const;
    std::string userRole(int id);
    void setLeadStatus(int id, LeadStatus status);
    void setTrialStatus(int id, LessonStatus status);
    void attachStudent(int student, int tutor);
    void detachStudent(int student, int tutor);
    void createSession(const std::string& tokenHash, int user, long long now);
    int userForSession(const std::string& tokenHash, long long now);
    void deleteSession(const std::string& tokenHash);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
