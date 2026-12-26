#include "orm.hpp"
#include "school.hpp"
#include "sqlite_orm/sqlite_orm.h"

#include <stdexcept>

namespace {
struct UserRecord {
    int id;
    std::string role;
    std::string name;
    std::optional<int> grade;
};

struct LeadRecord {
    int id;
    std::string status;
    std::string name, phone, goal;
    std::optional<int> tutor, slot;
    std::optional<std::string> day, hour;
    std::optional<int> subject;
};

struct TrialRecord {
    int id;
    std::string status;
};

struct SessionRecord {
    std::string tokenHash;
    int user;
    long long expires;
};

struct TutorProfileRecord {
    int tutor;
    int years;
    std::string about;
};
struct SubjectRecord {
    int id;
    std::string title;
};
struct AvailabilityRecord {
    int id;
    int tutor;
    std::string day;
    std::string hour;
};

struct LessonDebitRecord {
    int lesson;
    int subscription;
};

struct TutorSubjectRecord {
    int tutor;
    int subject;
};

struct StudentTutorRecord {
    int student;
    int tutor;
};

auto makeUserStorage(const char* filename) {
    using namespace sqlite_orm;
    return make_storage(
        filename,
        make_table("users", make_column("id", &UserRecord::id, primary_key()),
                   make_column("role", &UserRecord::role), make_column("name", &UserRecord::name),
                   make_column("grade", &UserRecord::grade)),
        make_table("tutor_subjects",
                   make_column("tutor", &TutorProfileRecord::tutor, primary_key()),
                   make_column("years", &TutorProfileRecord::years),
                   make_column("about", &TutorProfileRecord::about)),
        make_table("subjects", make_column("id", &SubjectRecord::id, primary_key()),
                   make_column("title", &SubjectRecord::title)),
        make_table("leads", make_column("id", &LeadRecord::id, primary_key()),
                   make_column("status", &LeadRecord::status),
                   make_column("name", &LeadRecord::name), make_column("phone", &LeadRecord::phone),
                   make_column("goal", &LeadRecord::goal), make_column("tutor", &LeadRecord::tutor),
                   make_column("slot", &LeadRecord::slot),
                   make_column("requested_day", &LeadRecord::day),
                   make_column("requested_hour", &LeadRecord::hour),
                   make_column("subject_id", &LeadRecord::subject)),
        make_table("trial_lessons", make_column("id", &TrialRecord::id, primary_key()),
                   make_column("status", &TrialRecord::status)),
        make_table("credentials", make_column("user", &CredentialData::user, primary_key()),
                   make_column("phone", &CredentialData::phone),
                   make_column("salt", &CredentialData::salt),
                   make_column("password_hash", &CredentialData::passwordHash),
                   make_column("iterations", &CredentialData::iterations)),
        make_table("sessions", make_column("token_hash", &SessionRecord::tokenHash, primary_key()),
                   make_column("user", &SessionRecord::user),
                   make_column("expires", &SessionRecord::expires)),
        make_table("availability", make_column("id", &AvailabilityRecord::id, primary_key()),
                   make_column("tutor", &AvailabilityRecord::tutor),
                   make_column("day", &AvailabilityRecord::day),
                   make_column("hour", &AvailabilityRecord::hour)),
        make_table("lesson_debits",
                   make_column("lesson", &LessonDebitRecord::lesson, primary_key()),
                   make_column("subscription", &LessonDebitRecord::subscription)),
        make_table("tutor_subject_links", make_column("tutor", &TutorSubjectRecord::tutor),
                   make_column("subject", &TutorSubjectRecord::subject),
                   primary_key(&TutorSubjectRecord::tutor, &TutorSubjectRecord::subject)),
        make_table("student_tutor_links", make_column("student", &StudentTutorRecord::student),
                   make_column("tutor", &StudentTutorRecord::tutor),
                   primary_key(&StudentTutorRecord::student, &StudentTutorRecord::tutor)));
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

int Orm::createUser(UserRole role, const std::string& name, std::optional<int> grade) {
    using namespace sqlite_orm;
    if (role != UserRole::Student && role != UserRole::Tutor && role != UserRole::Admin)
        throw std::invalid_argument("Invalid user role");
    const std::string value = role == UserRole::Student ? "student"
                              : role == UserRole::Tutor ? "tutor"
                                                        : "admin";
    return impl->storage.insert(UserRecord{0, value, name, grade});
}

void Orm::setLeadStatus(int id, LeadStatus status) {
    if (status == LeadStatus::Unknown)
        throw std::invalid_argument("Invalid lead status");
    using namespace sqlite_orm;
    impl->storage.update_all(set(c(&LeadRecord::status) = std::string(leadStatusToString(status))),
                             where(c(&LeadRecord::id) == id));
}

void Orm::setTrialStatus(int id, LessonStatus status) {
    if (status != LessonStatus::Scheduled && status != LessonStatus::Completed &&
        status != LessonStatus::Cancelled)
        throw std::invalid_argument("Invalid trial status");
    using namespace sqlite_orm;
    impl->storage.update_all(
        set(c(&TrialRecord::status) = std::string(lessonStatusToString(status))),
        where(c(&TrialRecord::id) == id));
}

void Orm::attachStudent(int student, int tutor) {
    using namespace sqlite_orm;
    auto condition =
        where(c(&StudentTutorRecord::student) == student && c(&StudentTutorRecord::tutor) == tutor);
    if (impl->storage.get_all<StudentTutorRecord>(condition).empty())
        impl->storage.replace(StudentTutorRecord{student, tutor});
}

void Orm::detachStudent(int student, int tutor) {
    using namespace sqlite_orm;
    impl->storage.remove_all<StudentTutorRecord>(where(c(&StudentTutorRecord::student) == student &&
                                                       c(&StudentTutorRecord::tutor) == tutor));
}

void Orm::createSession(const std::string& tokenHash, int user, long long now) {
    using namespace sqlite_orm;
    impl->storage.remove_all<SessionRecord>(where(c(&SessionRecord::expires) <= now));
    impl->storage.insert(
        SessionRecord{tokenHash, user, now + 28800},
        columns(&SessionRecord::tokenHash, &SessionRecord::user, &SessionRecord::expires));
}
int Orm::userForSession(const std::string& tokenHash, long long now) {
    auto session = impl->storage.get_pointer<SessionRecord>(tokenHash);
    return session && session->expires > now ? session->user : 0;
}
void Orm::deleteSession(const std::string& tokenHash) {
    impl->storage.remove<SessionRecord>(tokenHash);
}

std::optional<CredentialData> Orm::credentialByPhone(const std::string& phone) {
    using namespace sqlite_orm;
    auto rows = impl->storage.get_all<CredentialData>(where(c(&CredentialData::phone) == phone));
    if (rows.empty())
        return std::nullopt;
    return rows.front();
}
bool Orm::credentialExists(int user, const std::string& phone) {
    using namespace sqlite_orm;
    return !impl->storage
                .get_all<CredentialData>(
                    where(c(&CredentialData::user) == user || c(&CredentialData::phone) == phone))
                .empty();
}
void Orm::insertCredential(const CredentialData& credential) {
    using namespace sqlite_orm;
    impl->storage.insert(credential, columns(&CredentialData::user, &CredentialData::phone,
                                             &CredentialData::salt, &CredentialData::passwordHash,
                                             &CredentialData::iterations));
}

void Orm::assignSubject(int tutor, int subject) {
    using namespace sqlite_orm;
    auto condition =
        where(c(&TutorSubjectRecord::tutor) == tutor && c(&TutorSubjectRecord::subject) == subject);
    if (impl->storage.get_all<TutorSubjectRecord>(condition).empty())
        impl->storage.replace(TutorSubjectRecord{tutor, subject});
}
void Orm::unassignSubject(int tutor, int subject) {
    using namespace sqlite_orm;
    impl->storage.remove_all<TutorSubjectRecord>(where(c(&TutorSubjectRecord::tutor) == tutor &&
                                                       c(&TutorSubjectRecord::subject) == subject));
}
void Orm::removeSubjectAssignments(int subject) {
    using namespace sqlite_orm;
    impl->storage.remove_all<TutorSubjectRecord>(where(c(&TutorSubjectRecord::subject) == subject));
}
void Orm::revokeTutorAccess(int tutor) {
    using namespace sqlite_orm;
    impl->storage.remove_all<SessionRecord>(where(c(&SessionRecord::user) == tutor));
    impl->storage.remove_all<CredentialData>(where(c(&CredentialData::user) == tutor));
    impl->storage.remove_all<StudentTutorRecord>(where(c(&StudentTutorRecord::tutor) == tutor));
}

void Orm::debitLesson(int lesson, int subscription) {
    using namespace sqlite_orm;
    impl->storage.insert(LessonDebitRecord{lesson, subscription},
                         columns(&LessonDebitRecord::lesson, &LessonDebitRecord::subscription));
}

void Orm::addAvailability(int tutor, const std::string& day, const std::string& hour) {
    using namespace sqlite_orm;
    auto condition =
        where(c(&AvailabilityRecord::tutor) == tutor && c(&AvailabilityRecord::day) == day &&
              c(&AvailabilityRecord::hour) == hour);
    if (impl->storage.get_all<AvailabilityRecord>(condition).empty())
        impl->storage.insert(AvailabilityRecord{0, tutor, day, hour});
}
void Orm::removeAvailability(int id) { impl->storage.remove<AvailabilityRecord>(id); }

void Orm::renameUser(int id, const std::string& name) {
    using namespace sqlite_orm;
    impl->storage.update_all(set(c(&UserRecord::name) = name), where(c(&UserRecord::id) == id));
}
void Orm::editTutorProfile(int tutor, int years, const std::string& about) {
    using namespace sqlite_orm;
    impl->storage.update_all(
        set(c(&TutorProfileRecord::years) = years, c(&TutorProfileRecord::about) = about),
        where(c(&TutorProfileRecord::tutor) == tutor));
}
void Orm::addSubject(const std::string& title) { impl->storage.insert(SubjectRecord{0, title}); }
void Orm::renameSubject(int id, const std::string& title) {
    using namespace sqlite_orm;
    impl->storage.update_all(set(c(&SubjectRecord::title) = title),
                             where(c(&SubjectRecord::id) == id));
}

void Orm::createLead(const std::string& name, const std::string& phone, const std::string& goal,
                     const std::string& tutor, const std::string& slot, const std::string& day,
                     const std::string& hour, const std::string& subject) {
    using namespace sqlite_orm;
    auto number = [](const std::string& value) -> std::optional<int> {
        return value.empty() ? std::nullopt : std::optional<int>(integer(value));
    };
    auto text = [](const std::string& value) -> std::optional<std::string> {
        return value.empty() ? std::nullopt : std::optional<std::string>(value);
    };
    LeadRecord lead{0,         "new",      name,           phone, goal, number(tutor), number(slot),
                    text(day), text(hour), number(subject)};
    impl->storage.insert(lead);
}
