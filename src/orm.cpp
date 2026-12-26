#include "orm.hpp"
#include "school.hpp"
#include "sqlite_orm/sqlite_orm.h"

#include <algorithm>
#include <set>
#include <tuple>
#include <type_traits>
#include <stdexcept>

namespace {
struct SchemaVersion {
    int version;
};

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
    int lead, tutor;
    std::optional<int> student;
    std::string day, hour;
    int duration, subject;
};

struct SessionRecord {
    std::string tokenHash;
    int user;
    long long expires;
};

struct TutorProfileRecord {
    int tutor, subject;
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

struct TutorVisibility {
    int tutor, hidden;
};
struct SubjectVisibility {
    int subject, hidden;
};
struct RetiredTutor {
    int tutor;
};
struct RetiredSubject {
    int subject;
};
struct TutorPhoto {
    int tutor;
    std::string mime, data;
};
struct ApplicationRecord {
    int id, student, tutor, grade;
    std::string kind, wish;
    std::optional<std::string> day, hour;
    std::string status;
    std::optional<int> payment;
};
struct PaymentRecord {
    int id, student, tutor;
    std::string kind;
    int quantity, amount;
};
struct SubscriptionRecord {
    int id;
    std::string operation;
    int creator, student, tutor;
    std::string format;
    int quantity, discount, base;
    long long amount;
    int subject;
};
struct LessonRecord {
    int id, student, tutor;
    std::string format, group, day, hour;
    int duration, subject;
    std::string status;
    std::optional<long long> cancelAt;
    std::optional<int> markedBy;
    std::optional<long long> markedAt;
    std::string note;
};

struct SubjectView {
    int id;
    int hidden;
    int retired;
    int tutor_count;
    std::string title;
};

struct CatalogView {
    int tutor;
    int years;
    int subject;
    int hidden;
    int retired;
    std::string name;
    std::string title;
    std::string about;
};

struct SubjectLinkView {
    int tutor;
    int subject;
    int subject_hidden;
    int tutor_hidden;
    std::string title;
    std::string tutor_name;
};

struct StudentView {
    int id;
    std::string name;
    std::string phone;
};

struct StudentLinkView {
    int student;
    int tutor;
    std::string student_name;
    std::string tutor_name;
};

struct JournalView {
    int id;
    int student;
    int tutor;
    int grade;
    int balance;
    std::string kind;
    std::string status;
    std::optional<std::string> day;
    std::optional<std::string> hour;
    std::string pupil;
    std::string name;
    std::string title;
    std::string wish;
};

struct CreditView {
    int id;
    int student;
    int tutor;
    int quantity;
    int amount;
    int left_count;
    std::string kind;
    std::string student_name;
    std::string tutor_name;
};

struct PackageView {
    int id;
    int student;
    int tutor;
    int quantity;
    int discount;
    int base_rub;
    long long amount_kopecks;
    int remaining;
    int subject_id;
    std::string format;
    std::string title;
    std::string student_name;
    std::string tutor_name;
};

struct LessonView {
    int id;
    int student;
    int tutor;
    int duration_minutes;
    int charged;
    std::string format;
    std::string group_key;
    std::string day;
    std::string hour;
    std::string status;
    std::optional<long long> cancel_at;
    std::string note;
    std::string marker;
    std::string title;
    std::string student_name;
    std::string tutor_name;
};

struct TrialView {
    int id;
    std::optional<int> student;
    int tutor;
    int duration_minutes;
    std::string day;
    std::string hour;
    std::string status;
    std::string lead_name;
    std::string goal;
    std::string tutor_name;
    std::string title;
};

struct LeadView {
    int id;
    std::optional<int> subject_id;
    std::string name;
    std::string phone;
    std::string goal;
    std::string tutor_name;
    std::string title;
    std::string requested_day;
    std::string requested_hour;
    std::string status;
};

struct FreeSlotView {
    int id;
    int tutor;
    std::string day;
    std::string hour;
};

struct WeeklyView {
    std::string monday;
    int id;
    std::string name;
    int sessions;
    int completed;
    int charged;
    int cancelled;
    int pending;
};

auto makeSchoolStorage(const char* filename) {
    using namespace sqlite_orm;
    return make_storage(
        filename,
        make_table("schema_versions",
                   make_column("version", &SchemaVersion::version, primary_key())),
        make_table("users", make_column("id", &UserRecord::id, primary_key()),
                   make_column("role", &UserRecord::role), make_column("name", &UserRecord::name),
                   make_column("grade", &UserRecord::grade)),
        make_table("tutor_subjects",
                   make_column("tutor", &TutorProfileRecord::tutor, primary_key()),
                   make_column("subject", &TutorProfileRecord::subject),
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
                   make_column("status", &TrialRecord::status),
                   make_column("lead", &TrialRecord::lead),
                   make_column("tutor", &TrialRecord::tutor),
                   make_column("student", &TrialRecord::student),
                   make_column("day", &TrialRecord::day), make_column("hour", &TrialRecord::hour),
                   make_column("duration_minutes", &TrialRecord::duration),
                   make_column("subject_id", &TrialRecord::subject)),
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
                   primary_key(&StudentTutorRecord::student, &StudentTutorRecord::tutor)),
        make_table("tutor_visibility", make_column("tutor", &TutorVisibility::tutor, primary_key()),
                   make_column("hidden", &TutorVisibility::hidden)),
        make_table("subject_visibility",
                   make_column("subject", &SubjectVisibility::subject, primary_key()),
                   make_column("hidden", &SubjectVisibility::hidden)),
        make_table("retired_tutors", make_column("tutor", &RetiredTutor::tutor, primary_key())),
        make_table("retired_subjects",
                   make_column("subject", &RetiredSubject::subject, primary_key())),
        make_table("tutor_photos", make_column("tutor", &TutorPhoto::tutor, primary_key()),
                   make_column("mime", &TutorPhoto::mime),
                   make_column("data_base64", &TutorPhoto::data)),
        make_table("applications", make_column("id", &ApplicationRecord::id, primary_key()),
                   make_column("student", &ApplicationRecord::student),
                   make_column("tutor", &ApplicationRecord::tutor),
                   make_column("grade", &ApplicationRecord::grade),
                   make_column("kind", &ApplicationRecord::kind),
                   make_column("wish", &ApplicationRecord::wish),
                   make_column("day", &ApplicationRecord::day),
                   make_column("hour", &ApplicationRecord::hour),
                   make_column("status", &ApplicationRecord::status),
                   make_column("payment", &ApplicationRecord::payment)),
        make_table("payments", make_column("id", &PaymentRecord::id, primary_key()),
                   make_column("student", &PaymentRecord::student),
                   make_column("tutor", &PaymentRecord::tutor),
                   make_column("kind", &PaymentRecord::kind),
                   make_column("quantity", &PaymentRecord::quantity),
                   make_column("amount", &PaymentRecord::amount)),
        make_table("subscriptions", make_column("id", &SubscriptionRecord::id, primary_key()),
                   make_column("operation_key", &SubscriptionRecord::operation),
                   make_column("created_by", &SubscriptionRecord::creator),
                   make_column("student", &SubscriptionRecord::student),
                   make_column("tutor", &SubscriptionRecord::tutor),
                   make_column("format", &SubscriptionRecord::format),
                   make_column("quantity", &SubscriptionRecord::quantity),
                   make_column("discount", &SubscriptionRecord::discount),
                   make_column("base_rub", &SubscriptionRecord::base),
                   make_column("amount_kopecks", &SubscriptionRecord::amount),
                   make_column("subject_id", &SubscriptionRecord::subject)),
        make_table("lessons", make_column("id", &LessonRecord::id, primary_key()),
                   make_column("student", &LessonRecord::student),
                   make_column("tutor", &LessonRecord::tutor),
                   make_column("format", &LessonRecord::format),
                   make_column("group_key", &LessonRecord::group),
                   make_column("day", &LessonRecord::day), make_column("hour", &LessonRecord::hour),
                   make_column("duration_minutes", &LessonRecord::duration),
                   make_column("subject_id", &LessonRecord::subject),
                   make_column("status", &LessonRecord::status),
                   make_column("cancel_at", &LessonRecord::cancelAt),
                   make_column("marked_by", &LessonRecord::markedBy),
                   make_column("marked_at", &LessonRecord::markedAt),
                   make_column("note", &LessonRecord::note)),
        make_table("orm_subjects", make_column("id", &SubjectView::id),
                   make_column("hidden", &SubjectView::hidden),
                   make_column("retired", &SubjectView::retired),
                   make_column("tutor_count", &SubjectView::tutor_count),
                   make_column("title", &SubjectView::title)),
        make_table(
            "orm_catalog", make_column("tutor", &CatalogView::tutor),
            make_column("years", &CatalogView::years),
            make_column("subject", &CatalogView::subject),
            make_column("hidden", &CatalogView::hidden),
            make_column("retired", &CatalogView::retired), make_column("name", &CatalogView::name),
            make_column("title", &CatalogView::title), make_column("about", &CatalogView::about)),
        make_table("orm_subject_links", make_column("tutor", &SubjectLinkView::tutor),
                   make_column("subject", &SubjectLinkView::subject),
                   make_column("subject_hidden", &SubjectLinkView::subject_hidden),
                   make_column("tutor_hidden", &SubjectLinkView::tutor_hidden),
                   make_column("title", &SubjectLinkView::title),
                   make_column("tutor_name", &SubjectLinkView::tutor_name)),
        make_table("orm_students", make_column("id", &StudentView::id),
                   make_column("name", &StudentView::name),
                   make_column("phone", &StudentView::phone)),
        make_table("orm_student_links", make_column("student", &StudentLinkView::student),
                   make_column("tutor", &StudentLinkView::tutor),
                   make_column("student_name", &StudentLinkView::student_name),
                   make_column("tutor_name", &StudentLinkView::tutor_name)),
        make_table(
            "journal", make_column("id", &JournalView::id),
            make_column("student", &JournalView::student),
            make_column("tutor", &JournalView::tutor), make_column("grade", &JournalView::grade),
            make_column("balance", &JournalView::balance), make_column("kind", &JournalView::kind),
            make_column("status", &JournalView::status), make_column("day", &JournalView::day),
            make_column("hour", &JournalView::hour), make_column("pupil", &JournalView::pupil),
            make_column("name", &JournalView::name), make_column("title", &JournalView::title),
            make_column("wish", &JournalView::wish)),
        make_table("orm_credits", make_column("id", &CreditView::id),
                   make_column("student", &CreditView::student),
                   make_column("tutor", &CreditView::tutor),
                   make_column("quantity", &CreditView::quantity),
                   make_column("amount", &CreditView::amount),
                   make_column("left_count", &CreditView::left_count),
                   make_column("kind", &CreditView::kind),
                   make_column("student_name", &CreditView::student_name),
                   make_column("tutor_name", &CreditView::tutor_name)),
        make_table("orm_packages", make_column("id", &PackageView::id),
                   make_column("student", &PackageView::student),
                   make_column("tutor", &PackageView::tutor),
                   make_column("quantity", &PackageView::quantity),
                   make_column("discount", &PackageView::discount),
                   make_column("base_rub", &PackageView::base_rub),
                   make_column("amount_kopecks", &PackageView::amount_kopecks),
                   make_column("remaining", &PackageView::remaining),
                   make_column("subject_id", &PackageView::subject_id),
                   make_column("format", &PackageView::format),
                   make_column("title", &PackageView::title),
                   make_column("student_name", &PackageView::student_name),
                   make_column("tutor_name", &PackageView::tutor_name)),
        make_table(
            "orm_lessons", make_column("id", &LessonView::id),
            make_column("student", &LessonView::student), make_column("tutor", &LessonView::tutor),
            make_column("duration_minutes", &LessonView::duration_minutes),
            make_column("charged", &LessonView::charged),
            make_column("format", &LessonView::format),
            make_column("group_key", &LessonView::group_key), make_column("day", &LessonView::day),
            make_column("hour", &LessonView::hour), make_column("status", &LessonView::status),
            make_column("cancel_at", &LessonView::cancel_at),
            make_column("note", &LessonView::note), make_column("marker", &LessonView::marker),
            make_column("title", &LessonView::title),
            make_column("student_name", &LessonView::student_name),
            make_column("tutor_name", &LessonView::tutor_name)),
        make_table(
            "orm_trials", make_column("id", &TrialView::id),
            make_column("student", &TrialView::student), make_column("tutor", &TrialView::tutor),
            make_column("duration_minutes", &TrialView::duration_minutes),
            make_column("day", &TrialView::day), make_column("hour", &TrialView::hour),
            make_column("status", &TrialView::status),
            make_column("lead_name", &TrialView::lead_name), make_column("goal", &TrialView::goal),
            make_column("tutor_name", &TrialView::tutor_name),
            make_column("title", &TrialView::title)),
        make_table("orm_leads", make_column("id", &LeadView::id),
                   make_column("subject_id", &LeadView::subject_id),
                   make_column("name", &LeadView::name), make_column("phone", &LeadView::phone),
                   make_column("goal", &LeadView::goal),
                   make_column("tutor_name", &LeadView::tutor_name),
                   make_column("title", &LeadView::title),
                   make_column("requested_day", &LeadView::requested_day),
                   make_column("requested_hour", &LeadView::requested_hour),
                   make_column("status", &LeadView::status)),
        make_table("orm_free_slots", make_column("id", &FreeSlotView::id),
                   make_column("tutor", &FreeSlotView::tutor),
                   make_column("day", &FreeSlotView::day),
                   make_column("hour", &FreeSlotView::hour)),
        make_table("orm_weekly_work", make_column("monday", &WeeklyView::monday),
                   make_column("id", &WeeklyView::id), make_column("name", &WeeklyView::name),
                   make_column("sessions", &WeeklyView::sessions),
                   make_column("completed", &WeeklyView::completed),
                   make_column("charged", &WeeklyView::charged),
                   make_column("cancelled", &WeeklyView::cancelled),
                   make_column("pending", &WeeklyView::pending)));
}

using SchoolStorage = decltype(makeSchoolStorage(""));

// sqlite_orm keeps its connection handle protected; expose a scoped reference so
// existing prepared SQL and ORM queries participate in the same transaction.
struct SharedSchoolStorage : SchoolStorage {
    explicit SharedSchoolStorage(const char* filename)
        : SchoolStorage(makeSchoolStorage(filename)) {}
    using SchoolStorage::get_connection;
};
} // namespace

struct Orm::Impl {
    explicit Impl(const char* filename) : storage(filename), connection(storage.get_connection()) {}
    SharedSchoolStorage storage;
    sqlite_orm::internal::connection_ref connection;
};

Orm::Orm(const char* filename) : impl(std::make_unique<Impl>(filename)) {}
Orm::~Orm() = default;

sqlite3* Orm::connection() const { return impl->connection.get(); }

bool Orm::hasMigration(int version) {
    return static_cast<bool>(impl->storage.get_pointer<SchemaVersion>(version));
}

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

void Orm::createTutorProfile(int tutor, int subject, int years, const std::string& about,
                             bool hidden) {
    using namespace sqlite_orm;
    impl->storage.insert(TutorProfileRecord{tutor, subject, years, about},
                         columns(&TutorProfileRecord::tutor, &TutorProfileRecord::subject,
                                 &TutorProfileRecord::years, &TutorProfileRecord::about));
    assignSubject(tutor, subject);
    if (hidden)
        setTutorHidden(tutor, true);
}

void Orm::setTutorHidden(int tutor, bool hidden) {
    impl->storage.replace(TutorVisibility{tutor, hidden ? 1 : 0});
}
void Orm::setSubjectHidden(int subject, bool hidden) {
    impl->storage.replace(SubjectVisibility{subject, hidden ? 1 : 0});
}
void Orm::retireTutor(int tutor) {
    if (!impl->storage.get_pointer<RetiredTutor>(tutor))
        impl->storage.replace(RetiredTutor{tutor});
    setTutorHidden(tutor, true);
    revokeTutorAccess(tutor);
}
void Orm::retireSubject(int subject) {
    if (!impl->storage.get_pointer<RetiredSubject>(subject))
        impl->storage.replace(RetiredSubject{subject});
    setSubjectHidden(subject, true);
    removeSubjectAssignments(subject);
}
void Orm::savePhoto(int tutor, const std::string& mime, const std::string& data) {
    impl->storage.replace(TutorPhoto{tutor, mime, data});
}
void Orm::removePhoto(int tutor) { impl->storage.remove<TutorPhoto>(tutor); }

void Orm::createTrial(int lead, int tutor, std::optional<int> student, const std::string& day,
                      const std::string& hour, int subject) {
    impl->storage.insert(TrialRecord{0, "scheduled", lead, tutor, student, day, hour, 30, subject});
}
void Orm::createApplication(int student, int tutor, int grade, const std::string& kind,
                            const std::string& wish) {
    impl->storage.insert(
        ApplicationRecord{0, student, tutor, grade, kind, wish, {}, {}, "waiting", {}});
}
void Orm::setApplicationStatus(int id, ApplicationStatus status, std::optional<int> payment) {
    using namespace sqlite_orm;
    std::string value;
    switch (status) {
    case ApplicationStatus::Cancelled:
        value = "cancelled";
        break;
    case ApplicationStatus::Missed:
        value = "missed";
        break;
    case ApplicationStatus::Visited:
        value = "visited";
        break;
    default:
        throw std::invalid_argument("Invalid application status");
    }
    impl->storage.update_all(
        set(c(&ApplicationRecord::status) = value, c(&ApplicationRecord::payment) = payment),
        where(c(&ApplicationRecord::id) == id));
}
void Orm::scheduleApplication(int id, const std::string& day, const std::string& hour) {
    using namespace sqlite_orm;
    impl->storage.update_all(set(c(&ApplicationRecord::day) = std::optional<std::string>(day),
                                 c(&ApplicationRecord::hour) = std::optional<std::string>(hour),
                                 c(&ApplicationRecord::status) = std::string("confirmed")),
                             where(c(&ApplicationRecord::id) == id));
}
void Orm::createPayment(int student, int tutor, const std::string& kind, int quantity, int amount) {
    impl->storage.insert(PaymentRecord{0, student, tutor, kind, quantity, amount});
}
void Orm::createSubscription(const std::string& operation, int creator, int student, int tutor,
                             const std::string& format, int quantity, int discount, int base,
                             long long amount, int subject) {
    impl->storage.insert(SubscriptionRecord{0, operation, creator, student, tutor, format, quantity,
                                            discount, base, amount, subject});
}
void Orm::createLesson(int student, int tutor, const std::string& format, const std::string& group,
                       const std::string& day, const std::string& hour, int duration, int subject) {
    impl->storage.insert(LessonRecord{0,
                                      student,
                                      tutor,
                                      format,
                                      group,
                                      day,
                                      hour,
                                      duration,
                                      subject,
                                      "scheduled",
                                      {},
                                      {},
                                      {},
                                      ""});
}
void Orm::requestCancellation(int id, long long now) {
    using namespace sqlite_orm;
    impl->storage.update_all(set(c(&LessonRecord::status) = std::string("cancel_requested"),
                                 c(&LessonRecord::cancelAt) = std::optional<long long>(now)),
                             where(c(&LessonRecord::id) == id));
}
void Orm::finishLesson(int id, LessonStatus status, std::optional<long long> cancelAt, int markedBy,
                       long long now, const std::string& note) {
    using namespace sqlite_orm;
    if (status != LessonStatus::Completed && status != LessonStatus::Cancelled)
        throw std::invalid_argument("Invalid final lesson status");
    impl->storage.update_all(
        set(c(&LessonRecord::status) = std::string(lessonStatusToString(status)),
            c(&LessonRecord::cancelAt) = cancelAt,
            c(&LessonRecord::markedBy) = std::optional<int>(markedBy),
            c(&LessonRecord::markedAt) = std::optional<long long>(now),
            c(&LessonRecord::note) = note),
        where(c(&LessonRecord::id) == id));
}

namespace {
template <class T> std::string readText(const std::optional<T>& value) {
    if (!value)
        return "";
    if constexpr (std::is_same_v<T, std::string>)
        return *value;
    else
        return std::to_string(*value);
}
} // namespace

Rows Orm::read(ReadModel model, const Row& args, UserRole role) {
    using namespace sqlite_orm;
    using std::to_string;
    auto& storage = impl->storage;
    auto id = [&](size_t i) { return integer(args.at(i)); };
    auto user = [&] { return storage.get_pointer<UserRecord>(id(0)); };
    auto tutor = [&] { return storage.get_pointer<TutorProfileRecord>(id(0)); };
    auto subject = [&] { return storage.get_pointer<SubjectRecord>(id(0)); };
    auto subjectHidden = [&](int value) {
        auto row = storage.get_pointer<SubjectVisibility>(value);
        return row && row->hidden;
    };
    Rows result;
    if (model == ReadModel::Journal || model == ReadModel::Credits ||
        model == ReadModel::TrialCards || model == ReadModel::LessonCards ||
        model == ReadModel::PackageCards) {
        if (role != UserRole::Admin && role != UserRole::Student && role != UserRole::Tutor)
            throw Problem{403, "Откройте учебный кабинет."};
    }
    switch (model) {
    case ReadModel::UserExists:
    case ReadModel::StudentExists:
    case ReadModel::UserProfile: {
        auto row = user();
        if (row && (model != ReadModel::StudentExists || row->role == "student")) {
            if (model == ReadModel::UserProfile)
                result.push_back({row->role, row->name, readText(row->grade)});
            else
                result.push_back({to_string(row->id)});
        }
        break;
    }
    case ReadModel::TutorExists:
    case ReadModel::CatalogTutor:
    case ReadModel::ActiveTutorExists:
    case ReadModel::TutorOriginalSubject: {
        auto row = tutor();
        if (row &&
            (model != ReadModel::ActiveTutorExists || !storage.get_pointer<RetiredTutor>(id(0))))
            result.push_back(
                {to_string(model == ReadModel::TutorOriginalSubject ? row->subject : row->tutor)});
        break;
    }
    case ReadModel::SubjectExists:
    case ReadModel::VisibleSubjectExists:
    case ReadModel::ActiveSubjectExists:
    case ReadModel::VisibleSubjectTitle:
    case ReadModel::SubjectTitle: {
        auto row = subject();
        if (!row)
            break;
        if ((model == ReadModel::VisibleSubjectExists || model == ReadModel::VisibleSubjectTitle) &&
            subjectHidden(row->id))
            break;
        if (model == ReadModel::ActiveSubjectExists && storage.get_pointer<RetiredSubject>(row->id))
            break;
        result.push_back(
            {model == ReadModel::SubjectTitle || model == ReadModel::VisibleSubjectTitle
                 ? row->title
                 : to_string(row->id)});
        break;
    }
    case ReadModel::SubjectByTitle:
        for (const auto& row :
             storage.get_all<SubjectRecord>(where(c(&SubjectRecord::title) == args.at(0))))
            result.push_back({to_string(row.id)});
        break;
    case ReadModel::AllSubjects:
        for (const auto& row : storage.get_all<SubjectRecord>(order_by(&SubjectRecord::id)))
            result.push_back({to_string(row.id), row.title});
        break;
    case ReadModel::RetiredSubject:
        if (auto row = storage.get_pointer<RetiredSubject>(id(0)))
            result.push_back({to_string(row->subject)});
        break;
    case ReadModel::HiddenTutor:
        // The public apply form may contain malformed input; validate it before lookup.
        if (auto row = storage.get_pointer<TutorVisibility>(id(0)); row && row->hidden)
            result.push_back({to_string(row->tutor)});
        break;
    case ReadModel::TutorPhoto:
        if (auto row = storage.get_pointer<TutorPhoto>(id(0)))
            result.push_back({row->mime, row->data});
        break;
    case ReadModel::Availability:
        if (auto row = storage.get_pointer<AvailabilityRecord>(id(0)))
            result.push_back({to_string(row->tutor), row->day, row->hour});
        break;
    case ReadModel::MonthSlots:
        for (const auto& row : storage.get_all<AvailabilityRecord>(
                 where(c(&AvailabilityRecord::tutor) == id(0) &&
                       c(&AvailabilityRecord::day) >= args.at(1) + "-01" &&
                       c(&AvailabilityRecord::day) <= args.at(1) + "-31"),
                 multi_order_by(order_by(&AvailabilityRecord::day),
                                order_by(&AvailabilityRecord::hour))))
            result.push_back({to_string(row.id), row.day, row.hour});
        break;
    case ReadModel::StudentNames:
        for (const auto& row :
             storage.get_all<UserRecord>(where(c(&UserRecord::role) == std::string("student")),
                                         order_by(&UserRecord::name)))
            result.push_back({to_string(row.id), row.name});
        break;
    case ReadModel::DemoUsers: {
        auto users = storage.get_all<UserRecord>(order_by(&UserRecord::id));
        auto rank = [](const std::string& role) {
            return role == "admin" ? 0 : role == "student" ? 1 : 2;
        };
        std::stable_sort(users.begin(), users.end(),
                         [&](const auto& a, const auto& b) { return rank(a.role) < rank(b.role); });
        for (const auto& row : users)
            result.push_back({to_string(row.id), row.name, row.role});
        break;
    }
    case ReadModel::TutorProfile: {
        auto row = tutor();
        auto account = user();
        if (row && account)
            result.push_back({account->name, to_string(row->years), row->about});
        break;
    }
    case ReadModel::SubscriptionOperation:
        for (const auto& row : storage.get_all<SubscriptionRecord>(
                 where(c(&SubscriptionRecord::operation) == args.at(0))))
            result.push_back({to_string(row.student), to_string(row.tutor), row.format,
                              to_string(row.quantity), to_string(row.base),
                              to_string(row.subject)});
        break;
    case ReadModel::WaitingApplication:
        for (const auto& row : storage.get_all<ApplicationRecord>(where(
                 c(&ApplicationRecord::student) == id(0) && c(&ApplicationRecord::tutor) == id(1) &&
                 c(&ApplicationRecord::kind) == args.at(2) &&
                 c(&ApplicationRecord::status) == std::string("waiting"))))
            result.push_back({to_string(row.id)});
        break;
    case ReadModel::OccupiedApplications:
        for (const auto& row : storage.get_all<ApplicationRecord>(
                 where(c(&ApplicationRecord::day) == args.at(0) &&
                       c(&ApplicationRecord::hour) == args.at(1) &&
                       c(&ApplicationRecord::status) != std::string("cancelled"))))
            result.push_back({to_string(row.student), to_string(row.tutor), row.kind});
        break;
    case ReadModel::OccupiedLessons:
        for (const auto& row : storage.get_all<LessonRecord>(
                 where(c(&LessonRecord::day) == args.at(0) &&
                       c(&LessonRecord::status) != std::string("cancelled") &&
                       (c(&LessonRecord::student) == id(1) || c(&LessonRecord::tutor) == id(2)))))
            result.push_back({to_string(row.student), to_string(row.tutor), row.format, row.group,
                              row.hour, to_string(row.duration), to_string(row.subject)});
        break;
    case ReadModel::LessonCancellation:
    case ReadModel::LessonResult:
        if (auto row = storage.get_pointer<LessonRecord>(id(0))) {
            if (model == ReadModel::LessonCancellation)
                result.push_back({to_string(row->student), to_string(row->tutor), row->status,
                                  row->day, row->hour});
            else
                result.push_back({to_string(row->student), to_string(row->tutor), row->format,
                                  row->day, row->hour, to_string(row->duration), row->status,
                                  readText(row->cancelAt), to_string(row->subject)});
        }
        break;
    case ReadModel::LeadForConfirmation:
        if (auto row = storage.get_pointer<LeadRecord>(id(0)))
            result.push_back({row->status, readText(row->tutor), readText(row->day),
                              readText(row->hour), readText(row->subject)});
        break;
    case ReadModel::TrialForCancellation:
        if (auto row = storage.get_pointer<TrialRecord>(id(0)))
            result.push_back({to_string(row->lead), row->status});
        break;
    case ReadModel::DuplicateLead:
        for (const auto& row : storage.get_all<LeadRecord>(
                 where(c(&LeadRecord::name) == args.at(0) && c(&LeadRecord::phone) == args.at(1) &&
                       c(&LeadRecord::goal) == args.at(2)))) {
            if ((row.status == "new" || row.status == "contacted") &&
                readText(row.tutor) == args.at(3) && readText(row.day) == args.at(4) &&
                readText(row.hour) == args.at(5) && readText(row.subject) == args.at(6))
                result.push_back({to_string(row.id)});
        }
        break;
    case ReadModel::BusyTrials: {
        int student = args.at(2).empty() ? -1 : id(2);
        for (const auto& row : storage.get_all<TrialRecord>(
                 where(c(&TrialRecord::day) == args.at(0) &&
                       c(&TrialRecord::status) != std::string("cancelled") &&
                       (c(&TrialRecord::tutor) == id(1) || c(&TrialRecord::student) == student))))
            result.push_back({row.hour, to_string(row.duration)});
        break;
    }
    case ReadModel::BusyApplications: {
        int student = args.at(2).empty() ? -1 : id(2);
        for (const auto& row : storage.get_all<ApplicationRecord>(
                 where(c(&ApplicationRecord::day) == args.at(0) &&
                       c(&ApplicationRecord::status) != std::string("cancelled") &&
                       (c(&ApplicationRecord::tutor) == id(1) ||
                        c(&ApplicationRecord::student) == student))))
            result.push_back({readText(row.hour), "60"});
        break;
    }
    case ReadModel::BusyLessons: {
        int student = args.at(2).empty() ? -1 : id(2);
        for (const auto& row : storage.get_all<LessonRecord>(
                 where(c(&LessonRecord::day) == args.at(0) &&
                       c(&LessonRecord::status) != std::string("cancelled") &&
                       (c(&LessonRecord::tutor) == id(1) || c(&LessonRecord::student) == student))))
            result.push_back({row.hour, to_string(row.duration)});
        break;
    }
    case ReadModel::PublicSubjects:
    case ReadModel::AdminSubjects:
    case ReadModel::AvailableSubjects: {
        std::set<int> assigned;
        if ((model == ReadModel::PublicSubjects && !args.at(0).empty()) ||
            model == ReadModel::AvailableSubjects) {
            for (const auto& link :
                 storage.get_all<TutorSubjectRecord>(where(c(&TutorSubjectRecord::tutor) == id(0))))
                assigned.insert(link.subject);
        }
        auto rows = storage.get_all<SubjectView>(order_by(&SubjectView::title));
        if (model == ReadModel::AdminSubjects)
            std::stable_sort(rows.begin(), rows.end(),
                             [](const auto& a, const auto& b) { return a.hidden < b.hidden; });
        for (const auto& row : rows) {
            if (model == ReadModel::AdminSubjects) {
                if (!row.retired)
                    result.push_back({to_string(row.id), row.title, to_string(row.hidden)});
            } else if (!row.hidden) {
                if (model == ReadModel::AvailableSubjects && !assigned.count(row.id))
                    result.push_back({to_string(row.id), row.title});
                else if (model == ReadModel::PublicSubjects &&
                         (args.at(0).empty() || assigned.count(row.id)))
                    result.push_back({to_string(row.id), row.title, to_string(row.tutor_count)});
            }
        }
        break;
    }
    case ReadModel::PublicTutor:
    case ReadModel::PublicTutors:
    case ReadModel::AdminTutors:
    case ReadModel::CandidateTutors: {
        std::set<int> assigned;
        if (model == ReadModel::CandidateTutors)
            for (const auto& link : storage.get_all<TutorSubjectRecord>(
                     where(c(&TutorSubjectRecord::subject) == id(0))))
                assigned.insert(link.tutor);
        auto rows = storage.get_all<CatalogView>(order_by(&CatalogView::tutor));
        if (model == ReadModel::AdminTutors)
            std::stable_sort(rows.begin(), rows.end(),
                             [](const auto& a, const auto& b) { return a.hidden < b.hidden; });
        if (model == ReadModel::CandidateTutors)
            std::stable_sort(rows.begin(), rows.end(),
                             [](const auto& a, const auto& b) { return a.name < b.name; });
        for (const auto& row : rows) {
            if (model == ReadModel::AdminTutors) {
                if (!row.retired)
                    result.push_back({to_string(row.tutor), row.name, to_string(row.years),
                                      row.about, to_string(row.hidden)});
            } else if (model == ReadModel::CandidateTutors) {
                if (!row.retired && !assigned.count(row.tutor))
                    result.push_back({to_string(row.tutor), row.name, to_string(row.hidden)});
            } else if (!row.hidden && (model == ReadModel::PublicTutors || row.tutor == id(0)))
                result.push_back({to_string(row.tutor), row.name, row.title, to_string(row.years),
                                  row.about, to_string(row.subject)});
        }
        break;
    }
    case ReadModel::AssignedSubjects:
        for (const auto& row : storage.get_all<SubjectLinkView>(
                 where(c(&SubjectLinkView::tutor) == id(0)), order_by(&SubjectLinkView::title)))
            result.push_back({to_string(row.subject), row.title, to_string(row.subject_hidden)});
        break;
    case ReadModel::AssignedTutors:
        for (const auto& row :
             storage.get_all<SubjectLinkView>(where(c(&SubjectLinkView::subject) == id(0)),
                                              order_by(&SubjectLinkView::tutor_name)))
            result.push_back({row.tutor_name, to_string(row.tutor_hidden)});
        break;
    case ReadModel::StudentsWithPhoneByName:
    case ReadModel::StudentsWithPhoneById: {
        auto rows = storage.get_all<StudentView>(order_by(&StudentView::id));
        if (model == ReadModel::StudentsWithPhoneByName)
            std::stable_sort(rows.begin(), rows.end(),
                             [](const auto& a, const auto& b) { return a.name < b.name; });
        for (const auto& row : rows)
            result.push_back({to_string(row.id), row.name, row.phone});
        break;
    }
    case ReadModel::StudentTutors:
        for (const auto& row :
             storage.get_all<StudentLinkView>(where(c(&StudentLinkView::student) == id(0)),
                                              order_by(&StudentLinkView::tutor_name)))
            result.push_back({to_string(row.tutor), row.tutor_name});
        break;
    case ReadModel::TutorStudents:
        for (const auto& row :
             storage.get_all<StudentLinkView>(where(c(&StudentLinkView::tutor) == id(0)),
                                              order_by(&StudentLinkView::student_name)))
            result.push_back({row.student_name});
        break;
    case ReadModel::JournalEntry:
        for (const auto& row : storage.get_all<JournalView>(where(c(&JournalView::id) == id(0))))
            result.push_back({to_string(row.student), to_string(row.tutor), row.kind, row.status,
                              to_string(row.balance)});
        break;
    case ReadModel::Journal: {
        auto rows = role == UserRole::Admin ? storage.get_all<JournalView>()
                    : role == UserRole::Tutor
                        ? storage.get_all<JournalView>(where(c(&JournalView::tutor) == id(0)))
                        : storage.get_all<JournalView>(where(c(&JournalView::student) == id(0)));
        auto rank = [](const std::string& value) {
            return value == "waiting" ? 0 : value == "confirmed" ? 1 : 2;
        };
        std::sort(rows.begin(), rows.end(), [&](const auto& a, const auto& b) {
            return std::make_tuple(rank(a.status), a.day, a.hour, -a.id) <
                   std::make_tuple(rank(b.status), b.day, b.hour, -b.id);
        });
        for (const auto& row : rows) {
            if (role == UserRole::Tutor && row.status != "confirmed" && row.status != "visited" &&
                row.status != "missed")
                continue;
            result.push_back({to_string(row.id), to_string(row.student), to_string(row.tutor),
                              row.kind, row.status, readText(row.day), readText(row.hour),
                              to_string(row.grade), row.pupil, row.name, row.title,
                              to_string(row.balance), row.wish});
        }
        break;
    }
    case ReadModel::AvailableCredit:
        for (const auto& row : storage.get_all<CreditView>(
                 where(c(&CreditView::student) == id(0) && c(&CreditView::tutor) == id(1) &&
                       c(&CreditView::kind) == args.at(2) && c(&CreditView::left_count) > 0),
                 order_by(&CreditView::id), limit(1)))
            result.push_back({to_string(row.id)});
        break;
    case ReadModel::Credits: {
        auto rows = role == UserRole::Admin
                        ? storage.get_all<CreditView>(order_by(&CreditView::id).desc())
                    : role == UserRole::Tutor
                        ? storage.get_all<CreditView>(where(c(&CreditView::tutor) == id(0)),
                                                      order_by(&CreditView::id).desc())
                        : storage.get_all<CreditView>(where(c(&CreditView::student) == id(0)),
                                                      order_by(&CreditView::id).desc());
        for (const auto& row : rows)
            result.push_back({row.student_name, row.tutor_name, row.kind, to_string(row.quantity),
                              to_string(row.amount), to_string(row.left_count)});
        break;
    }
    case ReadModel::AvailablePackage:
        for (const auto& row : storage.get_all<PackageView>(
                 where(c(&PackageView::student) == id(0) && c(&PackageView::tutor) == id(1) &&
                       c(&PackageView::format) == args.at(2) &&
                       c(&PackageView::subject_id) == id(3) && c(&PackageView::remaining) > 0),
                 order_by(&PackageView::id), limit(1)))
            result.push_back({to_string(row.id)});
        break;
    case ReadModel::PackageCards: {
        auto rows = role == UserRole::Admin
                        ? storage.get_all<PackageView>(order_by(&PackageView::id).desc())
                    : role == UserRole::Tutor
                        ? storage.get_all<PackageView>(where(c(&PackageView::tutor) == id(0)),
                                                       order_by(&PackageView::id).desc())
                        : storage.get_all<PackageView>(where(c(&PackageView::student) == id(0)),
                                                       order_by(&PackageView::id).desc());
        for (const auto& row : rows)
            result.push_back({to_string(row.id), row.student_name, row.tutor_name, row.format,
                              to_string(row.quantity), to_string(row.discount),
                              to_string(row.base_rub), to_string(row.amount_kopecks),
                              to_string(row.remaining), row.title});
        break;
    }
    case ReadModel::LessonCards: {
        auto rows = role == UserRole::Admin ? storage.get_all<LessonView>()
                    : role == UserRole::Tutor
                        ? storage.get_all<LessonView>(where(c(&LessonView::tutor) == id(0)))
                        : storage.get_all<LessonView>(where(c(&LessonView::student) == id(0)));
        auto rank = [](const std::string& status) {
            return status == "cancel_requested" ? 0 : status == "scheduled" ? 1 : 2;
        };
        std::sort(rows.begin(), rows.end(), [&](const auto& a, const auto& b) {
            return std::make_tuple(rank(a.status), a.day, a.hour, a.id) <
                   std::make_tuple(rank(b.status), b.day, b.hour, b.id);
        });
        for (const auto& row : rows)
            result.push_back({to_string(row.id), row.student_name, row.tutor_name, row.format,
                              row.group_key, row.day, row.hour, to_string(row.duration_minutes),
                              row.status, readText(row.cancel_at), row.note, to_string(row.charged),
                              row.marker, row.title});
        break;
    }
    case ReadModel::TrialCards: {
        auto rows = role == UserRole::Admin ? storage.get_all<TrialView>()
                    : role == UserRole::Tutor
                        ? storage.get_all<TrialView>(where(c(&TrialView::tutor) == id(0)))
                        : storage.get_all<TrialView>(where(c(&TrialView::student) == id(0)));
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
            return std::tie(a.day, a.hour, a.id) < std::tie(b.day, b.hour, b.id);
        });
        for (const auto& row : rows)
            result.push_back({to_string(row.id), row.lead_name, row.tutor_name, row.title, row.day,
                              row.hour, row.status, row.goal, to_string(row.duration_minutes)});
        break;
    }
    case ReadModel::LeadCards: {
        auto rows = storage.get_all<LeadView>(order_by(&LeadView::id).desc());
        auto rank = [](const std::string& status) {
            return status == "new" ? 0 : status == "contacted" ? 1 : 2;
        };
        std::stable_sort(rows.begin(), rows.end(), [&](const auto& a, const auto& b) {
            return rank(a.status) < rank(b.status);
        });
        for (const auto& row : rows)
            result.push_back({to_string(row.id), row.name, row.phone, row.goal, row.tutor_name,
                              row.title, row.requested_day, row.requested_hour, row.status,
                              readText(row.subject_id)});
        break;
    }
    case ReadModel::FreeSlots:
        for (const auto& row : storage.get_all<FreeSlotView>(
                 where(c(&FreeSlotView::tutor) == id(0)),
                 multi_order_by(order_by(&FreeSlotView::day), order_by(&FreeSlotView::hour)))) {
            if ((args.at(1) == "%" || row.day.substr(0, 7) == args.at(1)) &&
                row.day + " " + row.hour > args.at(2))
                result.push_back({to_string(row.id), row.day, row.hour});
        }
        break;
    case ReadModel::WeeklyWork:
        for (const auto& row : storage.get_all<WeeklyView>(
                 where(c(&WeeklyView::monday) == args.at(0)), order_by(&WeeklyView::name)))
            result.push_back({to_string(row.id), row.name, to_string(row.sessions),
                              to_string(row.completed), to_string(row.charged),
                              to_string(row.cancelled), to_string(row.pending)});
        break;
    }
    return result;
}
