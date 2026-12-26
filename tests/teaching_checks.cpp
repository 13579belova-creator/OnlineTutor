#include "school.hpp"
#include <iostream>
#include <stdexcept>
using namespace std;
static void check(bool result, const string& name) {
    if (!result)
        throw runtime_error("FAIL: " + name);
    cout << "OK  " << name << endl;
}
int runTeachingTests() {
    School s(":memory:");
    s.queryForTests("UPDATE tutor_visibility SET hidden=0");
    string day = dateAfter(-2), future = dateAfter(2);
    auto refused = [&](int user, Form f, int code) {
        try {
            s.act(user, f);
        } catch (const Problem& p) {
            return p.code == code;
        }
        return false;
    };
    auto lesson = [&](const string& pupil, const string& tutor, const string& hour,
                      const string& format = "single", const string& group = "") {
        s.act(200, {{"action", "newlesson"},
                    {"student", pupil},
                    {"tutor", tutor},
                    {"format", format},
                    {"group_key", group},
                    {"day", day},
                    {"hour", hour},
                    {"duration", "60"}});
        return s.oneForTests("SELECT last_insert_rowid()")[0];
    };
    int operationNumber = 0;
    auto package = [&](const string& pupil, const string& tutor, const string& format,
                       const string& quantity, const string& price) {
        s.act(200, {{"action", "newpackage"},
                    {"operation_key", "test-" + to_string(++operationNumber)},
                    {"student", pupil},
                    {"tutor", tutor},
                    {"format", format},
                    {"quantity", quantity},
                    {"base_rub", price}});
        return s.oneForTests("SELECT last_insert_rowid()")[0];
    };
    auto q = s.quotePackage("1", "single", 5);
    check(q.baseRub == 1500 && q.discount == 5 && q.totalKopecks == 712500,
          "5 индивидуальных занятий по математике: 1500 ₽ и скидка 5% дают 7125 ₽");
    check(s.quotePackage("3", "single", 10).totalKopecks == 900000 &&
              s.quotePackage("3", "single", 15).totalKopecks == 1275000,
          "Пакеты 10 и 15 индивидуальных занятий учитывают скидки 10% и 15%");
    check(s.quotePackage("1", "group", 5).totalKopecks == 356250 && money(356250) == "3562,50 ₽",
          "Групповой пакет рассчитывается точно до копейки");
    check(s.quotePackage("1", "olympiad", 15).totalKopecks == 2550000,
          "Олимпиадная подготовка рассчитывается от 2000 ₽");
    check(refused(200,
                  {{"action", "newpackage"},
                   {"student", "101"},
                   {"tutor", "1"},
                   {"format", "single"},
                   {"quantity", "5"},
                   {"base_rub", "1000"}},
                  400),
          "Базовая цена математики ниже 1500 ₽ отклоняется");
    check(refused(200,
                  {{"action", "newpackage"},
                   {"student", "101"},
                   {"tutor", "3"},
                   {"format", "group"},
                   {"quantity", "5"},
                   {"base_rub", "750"}},
                  400),
          "Нельзя создать групповой пакет по английскому");
    check(refused(101, {{"action", "newpackage"}}, 403),
          "Ученик не учитывает оплату своего абонемента");
    string paid = package("101", "1", "single", "5", "1500");
    Form retry = {{"action", "newpackage"}, {"operation_key", "test-1"}, {"student", "101"},
                  {"tutor", "1"},           {"format", "single"},        {"quantity", "5"},
                  {"base_rub", "1500"}};
    s.act(200, retry);
    check(s.oneForTests("SELECT count(*) FROM subscriptions")[0] == "1",
          "Повтор запроса учёта оплаты не создаёт второй абонемент");
    retry["quantity"] = "10";
    check(refused(200, retry, 409), "Повтор ключа оплаты с другой суммой отклонён");
    string conducted = lesson("101", "1", "10:00");
    Form mark = {
        {"action", "finishlesson"}, {"id", conducted}, {"result", "completed"}, {"charge", "yes"}};
    check(refused(2, mark, 403), "Чужой преподаватель не отмечает результат урока");
    s.act(1, mark);
    check(s.oneForTests("SELECT remaining FROM subscription_balances WHERE id=?", {paid})[0] == "4",
          "Проведённое занятие списывает ровно одно из пяти");
    check(refused(1, mark, 409) &&
              s.oneForTests("SELECT remaining FROM subscription_balances WHERE id=?", {paid})[0] ==
                  "4",
          "Повторная отметка не списывает второе занятие");
    string early = lesson("101", "1", "12:00");
    s.act(1, {{"action", "finishlesson"},
              {"id", early},
              {"result", "cancelled"},
              {"charge", "no"},
              {"cancel_time", day + "T10:00"}});
    check(s.oneForTests("SELECT remaining FROM subscription_balances WHERE id=?", {paid})[0] == "4",
          "Отмена ровно за два часа не списывает занятие");
    string late = lesson("101", "1", "14:00");
    s.act(1, {{"action", "finishlesson"},
              {"id", late},
              {"result", "cancelled"},
              {"charge", "yes"},
              {"cancel_time", day + "T12:01"}});
    check(s.oneForTests("SELECT remaining FROM subscription_balances WHERE id=?", {paid})[0] == "3",
          "Отмена за час 59 минут списывает одно занятие");
    string exception = lesson("101", "1", "16:00");
    Form override = {
        {"action", "finishlesson"}, {"id", exception}, {"result", "completed"}, {"charge", "no"}};
    check(refused(1, override, 400), "Исключение из правила требует комментария");
    override["note"] = "Компенсационное занятие по согласованию";
    s.act(1, override);
    check(s.oneForTests("SELECT marked_by,note FROM lessons WHERE id=?", {exception}) ==
                  Row{"1", "Компенсационное занятие по согласованию"} &&
              s.oneForTests("SELECT remaining FROM subscription_balances WHERE id=?", {paid})[0] ==
                  "3",
          "Решение преподавателя и причина сохранены без списания");
    auto work = s.weeklyWork(day);
    Row math;
    for (const Row& r : work)
        if (r[0] == "1")
            math = r;
    check(!math.empty() && math[2] == "2" && math[4] == "2" && math[5] == "1",
          "Недельный отчёт отделяет два проведённых урока от одной отмены со списанием");
    package("101", "2", "group", "5", "750");
    package("102", "2", "group", "5", "750");
    string group1 = lesson("101", "2", "11:00", "group", "Физика ОГЭ 1"),
           group2 = lesson("102", "2", "11:00", "group", "Физика ОГЭ 1");
    s.act(2,
          {{"action", "finishlesson"}, {"id", group1}, {"result", "completed"}, {"charge", "yes"}});
    s.act(2,
          {{"action", "finishlesson"}, {"id", group2}, {"result", "completed"}, {"charge", "yes"}});
    Row physics;
    for (const Row& r : s.weeklyWork(day))
        if (r[0] == "2")
            physics = r;
    check(!physics.empty() && physics[2] == "1" && physics[3] == "2" && physics[4] == "2",
          "Групповое занятие двух учеников считается одним уроком преподавателя");
    string single = package("101", "3", "single", "1", "1000");
    string first = lesson("101", "3", "08:00"), second = lesson("101", "3", "09:00");
    s.act(3,
          {{"action", "finishlesson"}, {"id", first}, {"result", "completed"}, {"charge", "yes"}});
    check(refused(3,
                  {{"action", "finishlesson"},
                   {"id", second},
                   {"result", "completed"},
                   {"charge", "yes"}},
                  409) &&
              s.oneForTests("SELECT status FROM lessons WHERE id=?", {second})[0] == "scheduled",
          "Отказ при нулевом остатке не сохраняет частичное решение");
    bool blocked = false;
    try {
        s.queryForTests("INSERT INTO lesson_debits(lesson,subscription) VALUES(?,?)",
                        {second, single});
    } catch (const std::exception&) {
        blocked = true;
    }
    check(blocked && s.oneForTests("SELECT remaining FROM subscription_balances WHERE id=?",
                                   {single})[0] == "0",
          "Ограничение БД не позволяет списать абонемент ниже нуля");
    check(refused(200,
                  {{"action", "newlesson"},
                   {"student", "102"},
                   {"tutor", "1"},
                   {"format", "single"},
                   {"day", day},
                   {"hour", "10:30"},
                   {"duration", "60"}},
                  409),
          "Пересечение регулярных занятий преподавателя отклоняется");
    s.act(200, {{"action", "newlesson"},
                {"student", "101"},
                {"tutor", "2"},
                {"format", "single"},
                {"day", future},
                {"hour", "11:00"},
                {"duration", "60"}});
    string upcoming = s.oneForTests("SELECT last_insert_rowid()")[0];
    check(refused(2,
                  {{"action", "finishlesson"},
                   {"id", upcoming},
                   {"result", "completed"},
                   {"charge", "no"},
                   {"note", "Test"}},
                  409),
          "Будущее занятие нельзя отметить проведённым");
    s.act(2, {{"action", "addslot"}, {"day", future}, {"hour", "11:30"}});
    s.act(2, {{"action", "addslot"}, {"day", future}, {"hour", "12:00"}});
    check(s.freeSlots("2").size() == 1 && s.freeSlots("2")[0][2] == "12:00",
          "Регулярный часовой урок закрывает пересекающееся пробное");
    check(refused(102, {{"action", "requestcancel"}, {"id", upcoming}}, 403),
          "Ученик не запрашивает отмену чужого занятия");
    s.act(101, {{"action", "requestcancel"}, {"id", upcoming}});
    check(!s.oneForTests("SELECT cancel_at FROM lessons WHERE id=?", {upcoming})[0].empty(),
          "Время запроса отмены фиксируется сервером");
    s.act(
        2,
        {{"action", "finishlesson"}, {"id", upcoming}, {"result", "cancelled"}, {"charge", "no"}});
    check(s.freeSlots("2").size() == 2, "После подтверждённой ранней отмены время освобождается");
    check(s.weeklyWork(dateAfter(-30)).empty(),
          "Недельный отчёт не включает занятия другой недели");
    cout << "Проверки абонементов и учёта проведены." << endl;
    return 0;
}
