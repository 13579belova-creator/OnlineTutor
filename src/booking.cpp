#include "school.hpp"
#include "orm.hpp"
#include "states.hpp"
#include <fstream>
#include <sstream>
#include <ctime>
using namespace std;

namespace {
string localNow() {
    time_t now = time(nullptr);
    tm value = *localtime(&now);
    char out[17];
    strftime(out, sizeof out, "%Y-%m-%d %H:%M", &value);
    return out;
}
void checkedDay(const string& day) {
    for (int i = 0; i <= 180; ++i)
        if (day == dateAfter(i))
            return;
    throw Problem{400, "Выберите дату в ближайшие 180 дней."};
}
void checkedHour(const string& hour) {
    if (hour.size() != 5 || (hour.substr(2) != ":00" && hour.substr(2) != ":30") ||
        hour < "08:00" || hour > "21:30")
        throw Problem{400, "Выберите время с 08:00 до 21:30 с шагом 30 минут."};
    integer(hour.substr(0, 2));
}
string trimmed(string value) {
    auto start = value.find_first_not_of(" \t\r\n");
    if (start == string::npos)
        return "";
    return value.substr(start, value.find_last_not_of(" \t\r\n") - start + 1);
}
string textField(const string& value, size_t limit, const string& message) {
    string out = trimmed(value);
    if (out.empty() || out.size() > limit || out.find('\0') != string::npos)
        throw Problem{400, message};
    return out;
}
string phoneField(const string& raw) {
    if (raw.size() > 40)
        throw Problem{400, "Проверьте номер телефона."};
    string digits;
    for (char c : raw) {
        if (c >= '0' && c <= '9')
            digits += c;
        else if (string("+ ()-").find(c) == string::npos)
            throw Problem{400, "Проверьте номер телефона."};
    }
    if (digits.size() < 10 || digits.size() > 15)
        throw Problem{400, "В номере должно быть от 10 до 15 цифр."};
    if (digits.size() == 11 && digits[0] == '8')
        digits[0] = '7';
    return digits;
}
} // namespace

void School::migrateBooking() {
    ifstream input("data/001-booking.sql");
    if (!input)
        throw runtime_error("Missing data/001-booking.sql");
    ostringstream sql;
    sql << input.rdbuf();
    script(sql.str());
    // Check under the write lock so simultaneous startups cannot apply ALTER twice.
    script("BEGIN IMMEDIATE");
    try {
        if (query("SELECT version FROM schema_versions WHERE version=2").empty()) {
            ifstream migration("data/002-trial-duration.sql");
            if (!migration)
                throw runtime_error("Missing data/002-trial-duration.sql");
            ostringstream change;
            change << migration.rdbuf();
            script(change.str());
        }
        if (query("SELECT version FROM schema_versions WHERE version=3").empty()) {
            ifstream migration("data/003-accounts.sql");
            if (!migration)
                throw runtime_error("Missing data/003-accounts.sql");
            ostringstream change;
            change << migration.rdbuf();
            script(change.str());
        }
        if (query("SELECT version FROM schema_versions WHERE version=4").empty()) {
            ifstream migration("data/004-teaching.sql");
            if (!migration)
                throw runtime_error("Missing data/004-teaching.sql");
            ostringstream change;
            change << migration.rdbuf();
            script(change.str());
        }
        if (query("SELECT version FROM schema_versions WHERE version=5").empty()) {
            ifstream migration("data/005-catalog.sql");
            if (!migration)
                throw runtime_error("Missing data/005-catalog.sql");
            ostringstream change;
            change << migration.rdbuf();
            script(change.str());
        }
        if (query("SELECT version FROM schema_versions WHERE version=6").empty()) {
            ifstream migration("data/006-tutor-photos.sql");
            if (!migration)
                throw runtime_error("Missing data/006-tutor-photos.sql");
            ostringstream change;
            change << migration.rdbuf();
            script(change.str());
        }
        script("CREATE TABLE IF NOT EXISTS student_tutor_links(student INTEGER NOT NULL REFERENCES "
               "users(id), tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor), PRIMARY "
               "KEY(student,tutor))");
        script("CREATE TABLE IF NOT EXISTS retired_tutors(tutor INTEGER PRIMARY KEY REFERENCES "
               "tutor_subjects(tutor))");
        script("CREATE TABLE IF NOT EXISTS retired_subjects(subject INTEGER PRIMARY KEY REFERENCES "
               "subjects(id))");
        script("COMMIT");
    } catch (...) {
        script("ROLLBACK");
        throw;
    }
}

bool School::timeBusy(const string& tutor, const string& student, const string& day,
                      const string& hour, int duration, bool skipLegacy, bool skipRegular) {
    auto minutes = [](const string& value) {
        return integer(value.substr(0, 2)) * 60 + integer(value.substr(3, 2));
    };
    int start = minutes(hour);
    Rows booked = query("SELECT hour,duration_minutes FROM trial_lessons WHERE day=? AND "
                        "status<>'cancelled' AND (tutor=? OR (?<>'' AND student=?))",
                        {day, tutor, student, student});
    if (!skipLegacy) {
        Rows regular = query("SELECT hour,60 FROM applications WHERE day=? AND status<>'cancelled' "
                             "AND (tutor=? OR (?<>'' AND student=?))",
                             {day, tutor, student, student});
        booked.insert(booked.end(), regular.begin(), regular.end());
    }
    if (!skipRegular) {
        Rows regular = query("SELECT hour,duration_minutes FROM lessons WHERE day=? AND "
                             "status<>'cancelled' AND (tutor=? OR (?<>'' AND student=?))",
                             {day, tutor, student, student});
        booked.insert(booked.end(), regular.begin(), regular.end());
    }
    for (const Row& row : booked) {
        int other = minutes(row[0]);
        if (start < other + integer(row[1]) && other < start + duration)
            return true;
    }
    return false;
}

Rows School::freeSlots(const string& tutor, const string& month) {
    string a = "(cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER))";
    string p = "(cast(substr(p.hour,1,2) AS INTEGER)*60+cast(substr(p.hour,4,2) AS INTEGER))";
    string t = "(cast(substr(t.hour,1,2) AS INTEGER)*60+cast(substr(t.hour,4,2) AS INTEGER))";
    string l = "(cast(substr(l.hour,1,2) AS INTEGER)*60+cast(substr(l.hour,4,2) AS INTEGER))";
    return query(
        "SELECT a.id,a.day,a.hour FROM availability a "
        "WHERE a.tutor=? AND substr(a.day,1,7) LIKE ? AND a.day||' '||a.hour>? "
        "AND NOT EXISTS(SELECT 1 FROM tutor_visibility v WHERE v.tutor=a.tutor AND v.hidden=1) "
        "AND EXISTS(SELECT 1 FROM tutor_subject_links l WHERE l.tutor=a.tutor AND NOT "
        "EXISTS(SELECT 1 FROM subject_visibility sv WHERE sv.subject=l.subject AND sv.hidden=1)) "
        "AND NOT EXISTS(SELECT 1 FROM applications p WHERE p.tutor=a.tutor AND p.day=a.day AND "
        "p.status<>'cancelled' AND " +
            a + "<" + p + "+60 AND " + p + "<" + a +
            "+30) "
            "AND NOT EXISTS(SELECT 1 FROM trial_lessons t WHERE t.tutor=a.tutor AND t.day=a.day "
            "AND t.status<>'cancelled' AND " +
            a + "<" + t + "+t.duration_minutes AND " + t + "<" + a +
            "+30) "
            "AND NOT EXISTS(SELECT 1 FROM lessons l WHERE l.tutor=a.tutor AND l.day=a.day AND "
            "l.status<>'cancelled' AND " +
            a + "<" + l + "+l.duration_minutes AND " + l + "<" + a +
            "+30) "
            "ORDER BY a.day,a.hour",
        {tutor, month.empty() ? "%" : month, localNow()});
}

bool School::processBooking(int user, Form& f, UserRole role) {
    string action = f["action"], uid = to_string(user);
    auto requireRole = [&](UserRole expected) {
        if (role != expected)
            throw Problem{403, "Это действие недоступно выбранному профилю."};
    };
    auto active = [&](const string& tutor) { publicTutor(tutor); };

    if (action == "inquire") {
        string name = textField(f["name"], 240,
                                "Укажите имя. Значение отсутствует или слишком длинное."),
               phone = phoneField(f["phone"]);
        string goal = textField(f["goal"], 4000,
                                "Укажите цель занятий. Значение отсутствует или слишком длинное.");
        string tutor, slot, day, hour, subject;
        if (!f["subject_id"].empty()) {
            subject = to_string(integer(f["subject_id"]));
            one("SELECT id FROM subjects WHERE id=? AND NOT EXISTS(SELECT 1 FROM "
                "subject_visibility WHERE subject=? AND hidden=1)",
                {subject, subject});
        }
        if (!f["tutor"].empty()) {
            tutor = to_string(integer(f["tutor"]));
            active(tutor);
            subject = teachingSubject(tutor, subject);
        }
        if (!f["slot"].empty()) {
            slot = to_string(integer(f["slot"]));
            Row requested = one("SELECT tutor,day,hour FROM availability WHERE id=?", {slot});
            if (tutor.empty() || tutor != requested[0])
                throw Problem{400, "Выбранное время не относится к этому преподавателю."};
            bool found = false;
            for (const Row& row : freeSlots(tutor))
                if (row[0] == slot)
                    found = true;
            if (!found)
                throw Problem{409, "Этот час уже недоступен. Выберите другое время."};
            day = requested[1];
            hour = requested[2];
        }
        // An identical retry is harmless. A phone number alone is not a student's identity.
        if (!query("SELECT id FROM leads WHERE name=? AND phone=? AND goal=? AND ifnull(cast(tutor "
                   "AS TEXT),'')=? AND ifnull(requested_day,'')=? AND ifnull(requested_hour,'')=? "
                   "AND ifnull(cast(subject_id AS TEXT),'')=? AND status IN ('new','contacted')",
                   {name, phone, goal, tutor, day, hour, subject})
                 .empty())
            return true;
        query(
            "INSERT INTO leads(name,phone,goal,tutor,slot,requested_day,requested_hour,subject_id) "
            "VALUES(?,?,?,nullif(?,''),nullif(?,''),nullif(?,''),nullif(?,''),nullif(?,''))",
            {name, phone, goal, tutor, slot, day, hour, subject});
        return true;
    }
    if (action == "hidetutor" || action == "restoretutor") {
        requireRole(UserRole::Admin);
        string tutor = to_string(integer(f["tutor"]));
        one("SELECT tutor FROM catalog WHERE tutor=? AND NOT EXISTS(SELECT 1 FROM retired_tutors "
            "WHERE tutor=?)",
            {tutor, tutor});
        query("INSERT INTO tutor_visibility(tutor,hidden) VALUES(?,?) ON CONFLICT(tutor) DO UPDATE "
              "SET hidden=excluded.hidden",
              {tutor, action == "hidetutor" ? "1" : "0"});
        return true;
    }
    if (action == "addslot" || action == "monthslots") {
        requireRole(UserRole::Tutor);
        one("SELECT tutor FROM tutor_subjects WHERE tutor=?", {uid});
        if (action == "addslot") {
            checkedDay(f["day"]);
            checkedHour(f["hour"]);
            if (f["day"] + " " + f["hour"] <= localNow())
                throw Problem{400, "Укажите будущее время."};
            query("INSERT OR IGNORE INTO availability(tutor,day,hour) VALUES(?,?,?)",
                  {uid, f["day"], f["hour"]});
        } else {
            string month = f["month"];
            if (month.size() != 7 || month[4] != '-')
                throw Problem{400, "Выберите месяц."};
            bool hasDay = false, hasHour = false, hasMonth = false;
            for (int w = 0; w < 7; ++w)
                if (f["w" + to_string(w)] == "1")
                    hasDay = true;
            for (int m = 480; m <= 1290; m += 30)
                if (f["m" + to_string(m)] == "1" ||
                    (m % 60 == 0 && f["h" + to_string(m / 60)] == "1"))
                    hasHour = true;
            if (!hasDay || !hasHour)
                throw Problem{400, "Выберите хотя бы один день недели и час."};
            for (int i = 0; i <= 180; ++i) {
                string day = dateAfter(i);
                if (day.substr(0, 7) != month)
                    continue;
                hasMonth = true;
                tm d = {};
                d.tm_year = stoi(day.substr(0, 4)) - 1900;
                d.tm_mon = stoi(day.substr(5, 2)) - 1;
                d.tm_mday = stoi(day.substr(8, 2));
                d.tm_hour = 12;
                d.tm_isdst = -1;
                mktime(&d);
                if (f["w" + to_string(d.tm_wday)] != "1")
                    continue;
                for (int m = 480; m <= 1290; m += 30)
                    if (f["m" + to_string(m)] == "1" ||
                        (m % 60 == 0 && f["h" + to_string(m / 60)] == "1")) {
                        string hour = (m / 60 < 10 ? "0" : "") + to_string(m / 60) +
                                      (m % 60 == 0 ? ":00" : ":30");
                        if (day + " " + hour > localNow())
                            query(
                                "INSERT OR IGNORE INTO availability(tutor,day,hour) VALUES(?,?,?)",
                                {uid, day, hour});
                    }
            }
            if (!hasMonth)
                throw Problem{400, "Месяц должен попадать в ближайшие 180 дней."};
        }
        return true;
    }
    if (action == "removeslot") {
        requireRole(UserRole::Tutor);
        string id = to_string(integer(f["id"]));
        Row a = one("SELECT tutor,day,hour FROM availability WHERE id=?", {id});
        if (a[0] != uid)
            throw Problem{403, "Нельзя менять чужие свободные часы."};
        if (timeBusy(a[0], "", a[1], a[2], 30))
            throw Problem{
                409, "На это время уже назначено занятие. Сначала обратитесь к администратору."};
        query("DELETE FROM availability WHERE id=?", {id});
        return true;
    }
    if (action == "contactlead" || action == "rejectlead" || action == "confirmlead") {
        requireRole(UserRole::Admin);
        string id = to_string(integer(f["id"]));
        Row lead = one("SELECT "
                       "status,ifnull(tutor,''),ifnull(requested_day,''),ifnull(requested_hour,''),"
                       "ifnull(subject_id,'') FROM leads WHERE id=?",
                       {id});
        const LeadStatus leadStatus = leadStatusFromString(lead[0]);
        if (leadStatus != LeadStatus::New && leadStatus != LeadStatus::Contacted)
            throw Problem{409, "Заявка уже обработана."};
        if (action != "confirmlead") {
            orm->setLeadStatus(integer(id), action == "contactlead" ? LeadStatus::Contacted
                                                                    : LeadStatus::Rejected);
            return true;
        }
        string tutor = f["tutor"].empty() ? lead[1] : to_string(integer(f["tutor"]));
        if (tutor.empty() && f["slot"].empty())
            throw Problem{400, "Выберите преподавателя и время."};
        string day = f["day"].empty() ? lead[2] : f["day"],
               hour = f["hour"].empty() ? lead[3] : f["hour"];
        if (!f["slot"].empty()) {
            Row slot = one("SELECT tutor,day,hour FROM availability WHERE id=?",
                           {to_string(integer(f["slot"]))});
            tutor = slot[0];
            day = slot[1];
            hour = slot[2];
        }
        active(tutor);
        string subject =
            teachingSubject(tutor, f["subject_id"].empty() ? lead[4] : f["subject_id"]);
        checkedDay(day);
        checkedHour(hour);
        bool free = false;
        for (const Row& slot : freeSlots(tutor))
            if (slot[1] == day && slot[2] == hour)
                free = true;
        if (!free)
            throw Problem{
                409, "Час не опубликован или уже занят. Согласуйте другое время с преподавателем."};
        string student;
        if (!f["student"].empty()) {
            student = to_string(integer(f["student"]));
            one("SELECT id FROM users WHERE id=? AND role='student'", {student});
            if (timeBusy(tutor, student, day, hour, 30))
                throw Problem{409, "У ученика уже есть занятие в это время."};
        }
        query("INSERT INTO trial_lessons(lead,tutor,student,day,hour,duration_minutes,subject_id) "
              "VALUES(?,?,nullif(?,''),?,?,30,?)",
              {id, tutor, student, day, hour, subject});
        orm->setLeadStatus(integer(id), LeadStatus::Confirmed);
        return true;
    }
    if (action == "canceltrial") {
        requireRole(UserRole::Admin);
        string id = to_string(integer(f["id"]));
        Row t = one("SELECT lead,status FROM trial_lessons WHERE id=?", {id});
        if (lessonStatusFromString(t[1]) != LessonStatus::Scheduled)
            throw Problem{409, "Это занятие уже закрыто."};
        query("UPDATE trial_lessons SET status='cancelled' WHERE id=?", {id});
        orm->setLeadStatus(integer(t[0]), LeadStatus::Rejected);
        return true;
    }
    return false;
}
