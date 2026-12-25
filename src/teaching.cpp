#include "school.hpp"
#include <ctime>
#include <algorithm>
#include <iomanip>
#include <sstream>
using namespace std;

long long lessonTimestamp(const string& day, const string& hour) {
    if (day.size() != 10 || day[4] != '-' || day[7] != '-' || hour.size() != 5 || hour[2] != ':')
        throw Problem{400, "Проверьте дату и время."};
    tm value = {};
    value.tm_year = integer(day.substr(0, 4)) - 1900;
    value.tm_mon = integer(day.substr(5, 2)) - 1;
    value.tm_mday = integer(day.substr(8, 2));
    value.tm_hour = integer(hour.substr(0, 2));
    value.tm_min = integer(hour.substr(3, 2));
    value.tm_isdst = -1;
    if (value.tm_year < 100 || value.tm_year > 199 || value.tm_hour > 23 || value.tm_min > 59)
        throw Problem{400, "Проверьте дату и время."};
    time_t instant = mktime(&value);
    char date[11], clock[6];
    strftime(date, sizeof date, "%Y-%m-%d", &value);
    strftime(clock, sizeof clock, "%H:%M", &value);
    if (day != date || hour != clock)
        throw Problem{400, "Такой даты или времени не существует."};
    return static_cast<long long>(instant);
}
bool shouldChargeCancellation(long long start, long long cancelledAt) {
    return start - cancelledAt < 2 * 60 * 60; // Exactly two hours before: no charge.
}
string reportWeek(const string& date) {
    time_t instant =
        static_cast<time_t>(lessonTimestamp(date.empty() ? dateAfter(0) : date, "12:00"));
    tm value = *localtime(&instant);
    value.tm_mday -= (value.tm_wday + 6) % 7;
    value.tm_isdst = -1;
    mktime(&value);
    char out[11];
    strftime(out, sizeof out, "%Y-%m-%d", &value);
    return out;
}
string money(long long kopecks) {
    ostringstream out;
    out << kopecks / 100;
    if (kopecks % 100)
        out << ',' << setfill('0') << setw(2) << kopecks % 100;
    return out.str() + " ₽";
}
PackageQuote School::quotePackage(const string& tutor, const string& format, int count, int baseRub,
                                  const string& requested) {
    if (count != 1 && count != 5 && count != 10 && count != 15)
        throw Problem{400, "Выберите 1, 5, 10 или 15 занятий."};
    string subject = teachingSubject(tutor, requested);
    int minimum = 0;
    if (format == "single")
        minimum = (subject == "1" || subject == "2") ? 1500 : 1000;
    else if (format == "olympiad")
        minimum = 2000;
    else if (format == "group" && (subject == "1" || subject == "2"))
        minimum = 750;
    else
        throw Problem{400, "Групповые занятия доступны только по математике и физике."};
    if (baseRub == 0)
        baseRub = minimum;
    if ((format == "single" && subject != "1" && subject != "2" && baseRub != 1000) ||
        baseRub < minimum || baseRub > 1000000)
        throw Problem{400, "Укажите согласованную базовую цену не ниже цены направления."};
    int discount = count == 1 ? 0 : count;
    return {count, discount, baseRub, static_cast<long long>(baseRub) * count * (100 - discount)};
}
Rows School::weeklyWork(const string& date) {
    string monday = reportWeek(date);
    // Group rows represent students. Count a teacher's actual group session only once.
    return query(
        "SELECT u.id,u.name,"
        "count(DISTINCT CASE WHEN l.status='completed' THEN "
        "l.day||'|'||l.hour||'|'||l.format||'|'||l.group_key||'|'||l.subject_id END),"
        "sum(CASE WHEN l.status='completed' THEN 1 ELSE 0 END),"
        "sum(CASE WHEN d.lesson IS NOT NULL THEN 1 ELSE 0 END),"
        "sum(CASE WHEN l.status='cancelled' AND d.lesson IS NOT NULL THEN 1 ELSE 0 END),"
        "sum(CASE WHEN l.status IN ('scheduled','cancel_requested') THEN 1 ELSE 0 END) "
        "FROM lessons l JOIN users u ON u.id=l.tutor LEFT JOIN lesson_debits d ON d.lesson=l.id "
        "WHERE l.day>=? AND l.day<=date(?,'+6 days') GROUP BY u.id,u.name ORDER BY u.name",
        {monday, monday});
}

bool School::processTeaching(int user, Form& f, UserRole role) {
    string action = f["action"], uid = to_string(user);
    if (action == "newpackage" || action == "newlesson") {
        if (role != UserRole::Admin)
            throw Problem{403, "Доступно только администратору."};
        string student = to_string(integer(f["student"])), tutor = to_string(integer(f["tutor"]));
        one("SELECT id FROM users WHERE id=? AND role='student'", {student});
        Row profile = publicTutor(tutor, f["subject_id"]);
        string subject = profile[5];
        if (action == "newpackage") {
            int base = integer(f["base_rub"]);
            if (base == 0)
                throw Problem{400, "Укажите согласованную цену."};
            PackageQuote q =
                quotePackage(tutor, f["format"], integer(f["quantity"]), base, subject);
            string operation = f["operation_key"];
            if (operation.empty() || operation.size() > 100 ||
                operation.find_first_not_of(
                    "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_") !=
                    string::npos)
                throw Problem{400, "Форма оплаты устарела. Обновите страницу."};
            auto previous = query("SELECT student,tutor,format,quantity,base_rub,subject_id FROM "
                                  "subscriptions WHERE operation_key=?",
                                  {operation});
            if (!previous.empty()) {
                if (previous[0] != Row{student, tutor, f["format"], to_string(q.count),
                                       to_string(q.baseRub), subject})
                    throw Problem{409, "Этот запрос уже учтён с другими параметрами."};
                return true;
            }
            query("INSERT INTO "
                  "subscriptions(operation_key,created_by,student,tutor,format,quantity,discount,"
                  "base_rub,amount_kopecks,subject_id) VALUES(?,?,?,?,?,?,?,?,?,?)",
                  {operation, uid, student, tutor, f["format"], to_string(q.count),
                   to_string(q.discount), to_string(q.baseRub), to_string(q.totalKopecks),
                   subject});
            return true;
        }
        quotePackage(tutor, f["format"], 1, 0, subject);
        string day = f["day"], hour = f["hour"], group = f["group_key"];
        long long start = lessonTimestamp(day, hour);
        if (day < dateAfter(-180) || day > dateAfter(180))
            throw Problem{400, "Дата должна быть в пределах 180 дней до или после сегодняшней."};
        int duration = integer(f["duration"]);
        if (duration < 15 || duration > 180 || duration % 15 || hour < "08:00" || hour > "21:30" ||
            (hour.substr(3) != "00" && hour.substr(3) != "30") ||
            integer(hour.substr(0, 2)) * 60 + integer(hour.substr(3, 2)) + duration > 22 * 60)
            throw Problem{400, "Выберите начало с шагом 30 минут и длительность 15–180 минут. "
                               "Окончание не позже 22:00."};
        if (f["format"] == "group") {
            if (group.find_first_not_of(" \t\n\r") == string::npos || group.size() > 160)
                throw Problem{400, "Укажите название группы."};
        } else
            group = "";
        if (timeBusy(tutor, student, day, hour, duration, false, true))
            throw Problem{409, "Время занято пробным или занятием прежнего журнала."};
        auto occupied =
            query("SELECT student,tutor,format,group_key,hour,duration_minutes,subject_id FROM "
                  "lessons WHERE day=? AND status<>'cancelled' AND (student=? OR tutor=?)",
                  {day, student, tutor});
        for (const Row& row : occupied) {
            long long other = lessonTimestamp(day, row[4]);
            if (start >= other + integer(row[5]) * 60 || other >= start + duration * 60)
                continue;
            if (row[0] == student)
                throw Problem{409, "У ученика уже есть занятие в это время."};
            if (f["format"] != "group" || row[2] != "group" || row[3] != group || row[4] != hour ||
                row[5] != to_string(duration) || row[6] != subject)
                throw Problem{409, "У преподавателя уже есть другое занятие."};
        }
        query("INSERT INTO "
              "lessons(student,tutor,format,group_key,day,hour,duration_minutes,subject_id) "
              "VALUES(?,?,?,?,?,?,?,?)",
              {student, tutor, f["format"], group, day, hour, to_string(duration), subject});
        return true;
    }
    if (action == "requestcancel") {
        string id = to_string(integer(f["id"]));
        Row lesson = one("SELECT student,tutor,status,day,hour FROM lessons WHERE id=?", {id});
        if (role != UserRole::Admin && !(role == UserRole::Student && lesson[0] == uid))
            throw Problem{403, "Нельзя отменить чужое занятие."};
        if (lessonTimestamp(lesson[3], lesson[4]) <= time(nullptr))
            throw Problem{409, "Отменить можно только предстоящее занятие."};
        if (lessonStatusFromString(lesson[2]) != LessonStatus::Scheduled)
            throw Problem{409, "По этому занятию уже есть решение или запрос отмены."};
        query("UPDATE lessons SET status='cancel_requested',cancel_at=cast(strftime('%s','now') AS "
              "INTEGER) WHERE id=?",
              {id});
        return true;
    }
    if (action == "finishlesson") {
        string id = to_string(integer(f["id"]));
        Row lesson = one("SELECT "
                         "student,tutor,format,day,hour,duration_minutes,status,ifnull(cancel_at,''"
                         "),subject_id FROM lessons WHERE id=?",
                         {id});
        if (role != UserRole::Admin && !(role == UserRole::Tutor && lesson[1] == uid))
            throw Problem{
                403,
                "Отметить результат может только назначенный преподаватель или администратор."};
        if (lessonStatusFromString(lesson[6]) != LessonStatus::Scheduled &&
            lessonStatusFromString(lesson[6]) != LessonStatus::CancelRequested)
            throw Problem{409, "Результат уже сохранён. Повторного списания не будет."};
        const auto result = lessonStatusFromString(f["result"]);
        bool done = result == LessonStatus::Completed;
        if (!done && result != LessonStatus::Cancelled)
            throw Problem{400, "Выберите результат занятия."};
        if (f["charge"] != "yes" && f["charge"] != "no")
            throw Problem{400, "Явно выберите, списывать ли занятие."};
        bool charge = f["charge"] == "yes";
        long long start = lessonTimestamp(lesson[3], lesson[4]), now = time(nullptr),
                  cancelAt = now;
        if (done && start + integer(lesson[5]) * 60 > now)
            throw Problem{409, "Проведённым можно отметить только закончившееся занятие."};
        if (!done) {
            if (!f["cancel_time"].empty()) {
                if (f["cancel_time"].size() != 16 || f["cancel_time"][10] != 'T')
                    throw Problem{400, "Проверьте время отмены."};
                cancelAt =
                    lessonTimestamp(f["cancel_time"].substr(0, 10), f["cancel_time"].substr(11));
                if (cancelAt > now)
                    throw Problem{400, "Время отмены не может быть в будущем."};
            } else if (!lesson[7].empty())
                cancelAt = stoll(lesson[7]);
        }
        bool recommended = done || shouldChargeCancellation(start, cancelAt);
        string note = f["note"];
        if (note.size() > 4000)
            throw Problem{400, "Комментарий слишком длинный."};
        if (charge != recommended && note.find_first_not_of(" \t\r\n") == string::npos)
            throw Problem{400, "Укажите причину решения, отличающегося от правила списания."};
        if (charge) {
            auto packages =
                query("SELECT id FROM subscription_balances WHERE student=? AND tutor=? AND "
                      "format=? AND subject_id=? AND remaining>0 ORDER BY id LIMIT 1",
                      {lesson[0], lesson[1], lesson[2], lesson[8]});
            if (packages.empty())
                throw Problem{409, "Нет оплаченных занятий у этого преподавателя. Администратор "
                                   "должен учесть оплату абонемента."};
            query("INSERT INTO lesson_debits(lesson,subscription) VALUES(?,?)",
                  {id, packages[0][0]});
        }
        query("UPDATE lessons SET status=?,cancel_at=nullif(?,''),marked_by=?,marked_at=?,note=? "
              "WHERE id=?",
              {string(lessonStatusToString(result)), done ? "" : to_string(cancelAt), uid,
               to_string(now), note, id});
        return true;
    }
    return false;
}
