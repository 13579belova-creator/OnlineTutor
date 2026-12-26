#pragma once
#include "states.hpp"
#include "read_model.hpp"
#include <string>
#include <memory>
#include <map>
#include <vector>
#include "sqlite3.h"

using Form = std::map<std::string, std::string>;
using Row = std::vector<std::string>;
using Rows = std::vector<Row>;

struct Problem {
    int code;
    std::string message;
};

std::string dateAfter(int days);
int integer(const std::string& value);
long long lessonTimestamp(const std::string& day, const std::string& hour);
bool shouldChargeCancellation(long long start, long long cancelledAt);
std::string reportWeek(const std::string& date);
std::string money(long long kopecks);
struct PackageQuote {
    int count, discount, baseRub;
    long long totalKopecks;
};

class Orm;

class School {
    friend class Auth;
    std::unique_ptr<Orm> orm;
    sqlite3* db = nullptr;
    void process(int user, Form& form);
    void script(const std::string& sql);
    void migrateBooking();
    void saveTutorPhoto(const std::string& tutor, const Form& form);
    bool processBooking(int user, Form& form, UserRole role);
    bool processTeaching(int user, Form& form, UserRole role);
    bool processCatalog(int user, Form& form, UserRole role);

  public:
    explicit School(const char* file);
    ~School();
    School(const School&) = delete;
    School& operator=(const School&) = delete;
    Rows read(ReadModel model, const Row& args = {}, UserRole role = UserRole::Guest);
    Row readOne(ReadModel model, const Row& args = {}, UserRole role = UserRole::Guest);
    // Direct SQL is intentionally available only to the test harness.
    Rows queryForTests(const std::string& sql, const Row& args = {});
    Row oneForTests(const std::string& sql, const Row& args = {});
    void act(int user, Form form);
    Rows freeSlots(const std::string& tutor, const std::string& month = "");
    bool timeBusy(const std::string& tutor, const std::string& student, const std::string& day,
                  const std::string& hour, int duration, bool skipLegacy = false,
                  bool skipRegular = false);
    PackageQuote quotePackage(const std::string& tutor, const std::string& format, int count,
                              int baseRub = 0, const std::string& subject = "");
    Rows weeklyWork(const std::string& date);
    Rows publicSubjects(const std::string& tutor = "");
    Rows publicTutors(const std::string& subject = "");
    std::string teachingSubject(const std::string& tutor, const std::string& requested = "");
    Row publicTutor(const std::string& tutor, const std::string& subject = "");
};

int price(const std::string& kind);
int runTests();
