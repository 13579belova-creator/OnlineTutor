#pragma once

#include "states.hpp"
#include <memory>
#include <optional>
#include <string>

struct sqlite3;
struct CredentialData {
    int user;
    std::string phone;
    std::string salt;
    std::string passwordHash;
    int iterations;
};

// Owns the ORM storage and its SQLite connection for the entire School lifetime.
class Orm {
  public:
    explicit Orm(const char* filename);
    ~Orm();
    Orm(const Orm&) = delete;
    Orm& operator=(const Orm&) = delete;

    sqlite3* connection() const;
    std::string userRole(int id);
    int createUser(UserRole role, const std::string& name, std::optional<int> grade = std::nullopt);
    void setLeadStatus(int id, LeadStatus status);
    void setTrialStatus(int id, LessonStatus status);
    void attachStudent(int student, int tutor);
    void detachStudent(int student, int tutor);
    void assignSubject(int tutor, int subject);
    void unassignSubject(int tutor, int subject);
    void removeSubjectAssignments(int subject);
    void revokeTutorAccess(int tutor);
    void debitLesson(int lesson, int subscription);
    void addAvailability(int tutor, const std::string& day, const std::string& hour);
    void removeAvailability(int id);
    void createLead(const std::string& name, const std::string& phone, const std::string& goal,
                    const std::string& tutor, const std::string& slot, const std::string& day,
                    const std::string& hour, const std::string& subject);
    void renameUser(int id, const std::string& name);
    void editTutorProfile(int tutor, int years, const std::string& about);
    void addSubject(const std::string& title);
    void renameSubject(int id, const std::string& title);
    void createSession(const std::string& tokenHash, int user, long long now);
    int userForSession(const std::string& tokenHash, long long now);
    void deleteSession(const std::string& tokenHash);
    std::optional<CredentialData> credentialByPhone(const std::string& phone);
    bool credentialExists(int user, const std::string& phone);
    void insertCredential(const CredentialData& credential);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
