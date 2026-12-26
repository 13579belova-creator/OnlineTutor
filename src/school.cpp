#include "school.hpp"
#include "orm.hpp"
#include "database.hpp"
#include <fstream>
#include <sstream>
#include <ctime>
using namespace std;

int integer(const string& value) {
    if (value.empty() || value.size() > 8 || value.find_first_not_of("0123456789") != string::npos)
        throw Problem{400, "Проверь числовые поля."};
    return stoi(value);
}

string dateAfter(int days) {
    time_t now = time(nullptr);
    tm date = *localtime(&now);
    date.tm_hour = 12;
    date.tm_mday += days;
    date.tm_isdst = -1;
    mktime(&date);
    char result[11];
    strftime(result, sizeof result, "%Y-%m-%d", &date);
    return result;
}

Rows School::queryForTests(const string& sql, const Row& args) {
    Query q(db, sql.c_str());
    for (size_t i = 0; i < args.size(); ++i)
        q.bind(static_cast<int>(i) + 1, args[i]);
    Rows result;
    while (q.next()) {
        Row row;
        for (int col = 0; col < q.size(); ++col)
            row.push_back(q.text(col));
        result.push_back(row);
    }
    return result;
}

Row School::oneForTests(const string& sql, const Row& args) {
    Rows rows = queryForTests(sql, args);
    if (rows.empty())
        throw Problem{404, "Запись не найдена."};
    return rows.front();
}

Rows School::read(ReadModel model, const Row& args, UserRole role) {
    return orm->read(model, args, role);
}

Row School::readOne(ReadModel model, const Row& args, UserRole role) {
    Rows rows = read(model, args, role);
    if (rows.empty())
        throw Problem{404, "Запись не найдена."};
    return rows.front();
}

void School::script(const string& sql) {
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK)
        throw runtime_error(sqlite3_errmsg(db));
}

School::School(const char* file) {
    ifstream input("data/demo.sql");
    if (!input)
        throw runtime_error("Open the folder containing data/demo.sql");
    ostringstream sql;
    sql << input.rdbuf();
    try {
        orm = make_unique<Orm>(file);
        db = orm->connection();
        sqlite3_busy_timeout(db, 2000);
        script("PRAGMA foreign_keys=ON;");
        script(sql.str());
        migrateBooking();
    } catch (...) {
        throw;
    }
}

School::~School() = default;

int price(const string& kind) { return kind == "single" ? 1000 : 750; }

void School::act(int user, Form form) {
    script("BEGIN IMMEDIATE");
    try {
        process(user, form);
        script("COMMIT");
    } catch (...) {
        script("ROLLBACK");
        throw;
    }
}

void School::process(int user, Form& f) {
    string uid = to_string(user);
    UserRole role = user == 0 ? UserRole::Guest : userRoleFromString(orm->userRole(user));
    if (processCatalog(user, f, role))
        return;
    if (processBooking(user, f, role))
        return;
    if (processTeaching(user, f, role))
        return;
    if (user == 0)
        throw Problem{403, "Откройте учебный кабинет для этого действия."};
    string action = f["action"];
    if ((action == "newstudent" || action == "newtutor") && role != UserRole::Admin)
        throw Problem{403, "Добавлять пользователей может только администратор."};

    if ((action == "newstudent" || action == "newtutor") && role == UserRole::Admin) {
        string name = f["name"];
        if (name.find_first_not_of(" \n\t\r") == string::npos || name.size() > 180)
            throw Problem{400, "Проверь имя."};
        if (action == "newstudent") {
            int grade = integer(f["grade"]);
            if (grade < 1 || grade > 11)
                throw Problem{400, "Допустимы классы с 1 по 11."};
            orm->createUser(UserRole::Student, name, grade);
        } else {
            string subject = f["subject_id"];
            if (subject.empty()) {
                Row existing = readOne(ReadModel::SubjectByTitle, {f["subject"]});
                subject = existing[0];
            }
            subject = to_string(integer(subject));
            readOne(ReadModel::VisibleSubjectExists, {subject});
            if (integer(f["years"]) > 80 || f["about"].size() > 4000)
                throw Problem{400, "Проверьте стаж и описание преподавателя."};
            string newId = to_string(orm->createUser(UserRole::Tutor, name));
            orm->createTutorProfile(integer(newId), integer(subject), integer(f["years"]),
                                    f["about"], false);
            saveTutorPhoto(newId, f);
        }
        return;
    }

    if (action == "apply" && role == UserRole::Student) {
        if (!read(ReadModel::HiddenTutor, {f["tutor"]}).empty())
            throw Problem{409, "Преподаватель удалён из каталога."};
        string tutor = to_string(integer(f["tutor"]));
        string subject = publicTutor(tutor)[5];
        string kind = f["kind"];
        if (kind != "single" && kind != "oge" && kind != "ege")
            throw Problem{400, "Выбери формат."};
        if (kind != "single" && subject != "1" && subject != "2")
            throw Problem{400, "Группы есть только по математике и физике."};
        int grade = integer(f["grade"]);
        if (grade < 1 || grade > 11)
            throw Problem{400, "Укажи класс от 1 до 11."};
        if (f["wish"].find_first_not_of(" \n\t\r") == string::npos || f["wish"].size() > 1600)
            throw Problem{400, "Напиши, когда тебе удобно заниматься."};
        if (!read(ReadModel::WaitingApplication, {uid, tutor, kind}).empty())
            throw Problem{409, "Такая заявка уже на рассмотрении."};
        orm->createApplication(user, integer(tutor), grade, kind, f["wish"]);
        return;
    }

    if ((action == "schedule" || action == "pay") && role != UserRole::Admin)
        throw Problem{403, "Доступно только администратору."};
    string id = to_string(integer(f["id"]));
    Row a = readOne(ReadModel::JournalEntry, {id});
    string student = a[0], tutor = a[1], kind = a[2];
    const ApplicationStatus status = applicationStatusFromString(a[3]);
    int balance = integer(a[4]);

    if (action == "cancel" && (role == UserRole::Admin || uid == student)) {
        if (status != ApplicationStatus::Waiting && status != ApplicationStatus::Confirmed)
            throw Problem{409, "Заявка уже закрыта."};
        orm->setApplicationStatus(integer(id), ApplicationStatus::Cancelled);
        return;
    }
    if (action == "schedule") {
        if (status != ApplicationStatus::Waiting)
            throw Problem{409, "Заявка уже обработана."};
        string day = f["day"], hour = f["hour"];
        bool valid = false;
        for (int i = 0; i <= 60; ++i)
            if (day == dateAfter(i))
                valid = true;
        if (!valid || hour.size() != 5 || hour.substr(2) != ":00" || hour < "08:00" ||
            hour > "21:00")
            throw Problem{400, "Выбери дату в ближайшие 60 дней и целый час с 08:00 до 21:00."};
        integer(hour.substr(0, 2));
        if (timeBusy(tutor, student, day, hour, 60, true))
            throw Problem{409, "Это время уже занято пробным занятием."};
        Rows occupied = read(ReadModel::OccupiedApplications, {day, hour});
        int seats = 0;
        for (const Row& row : occupied) {
            if (row[0] == student)
                throw Problem{409, "У ученика уже есть занятие в это время."};
            if (row[1] != tutor)
                continue;
            if (kind == "single" || row[2] != kind)
                throw Problem{409, "У преподавателя уже есть другое занятие."};
            ++seats;
        }
        if (seats >= 5)
            throw Problem{409, "В группе уже пять учеников."};
        orm->scheduleApplication(integer(id), day, hour);
        return;
    }

    if (status != ApplicationStatus::Confirmed)
        throw Problem{409, "Сначала нужно назначить занятие."};
    if (action == "pay") {
        int count = integer(f["count"]);
        if (count != 1 && count != 4 && count != 8)
            throw Problem{400, "Выбери 1, 4 или 8 занятий."};
        if (balance > 0)
            throw Problem{409, "Сначала используй оставшиеся занятия."};
        orm->createPayment(integer(student), integer(tutor), kind, count, count * price(kind));
        return;
    }
    if ((action == "visit" || action == "miss") && role == UserRole::Tutor && uid == tutor) {
        if (action == "miss") {
            orm->setApplicationStatus(integer(id), ApplicationStatus::Missed);
        } else {
            if (balance < 1)
                throw Problem{409, "Нет оплаченных занятий. Обратись к администратору."};
            Row pay = readOne(ReadModel::AvailableCredit, {student, tutor, kind});
            orm->setApplicationStatus(integer(id), ApplicationStatus::Visited, integer(pay[0]));
        }
        return;
    }
    throw Problem{403, "У выбранного профиля нет такого действия."};
}
