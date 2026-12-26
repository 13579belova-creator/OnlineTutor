#pragma once

#include "states.hpp"
#include "read_model.hpp"
#include <vector>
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
    bool hasMigration(int version);
    std::vector<std::vector<std::string>> read(ReadModel model,
                                               const std::vector<std::string>& args, UserRole role);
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

    void createTutorProfile(int tutor, int subject, int years, const std::string& about,
                            bool hidden);
    void setTutorHidden(int tutor, bool hidden);
    void setSubjectHidden(int subject, bool hidden);
    void retireTutor(int tutor);
    void retireSubject(int subject);
    void savePhoto(int tutor, const std::string& mime, const std::string& data);
    void removePhoto(int tutor);
    void createTrial(int lead, int tutor, std::optional<int> student, const std::string& day,
                     const std::string& hour, int subject);
    void createApplication(int student, int tutor, int grade, const std::string& kind,
                           const std::string& wish);
    void setApplicationStatus(int id, ApplicationStatus status, std::optional<int> payment = {});
    void scheduleApplication(int id, const std::string& day, const std::string& hour);
    void createPayment(int student, int tutor, const std::string& kind, int quantity, int amount);
    void createSubscription(const std::string& operation, int creator, int student, int tutor,
                            const std::string& format, int quantity, int discount, int base,
                            long long amount, int subject);
    void createLesson(int student, int tutor, const std::string& format, const std::string& group,
                      const std::string& day, const std::string& hour, int duration, int subject);
    void requestCancellation(int id, long long now);
    void finishLesson(int id, LessonStatus status, std::optional<long long> cancelAt, int markedBy,
                      long long now, const std::string& note);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
