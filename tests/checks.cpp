#include "school.hpp"
#include "states.hpp"
#include <iostream>
#include <stdexcept>
using namespace std;

static void check(bool passed, const string& title) {
    if (!passed)
        throw runtime_error("FAIL: " + title);
    cout << "OK  " << title << endl;
}

int runOrmTests();
int runBookingTests();
int runAuthTests();
int runTeachingTests();
int runCatalogTests();

int runTests() {
    check(leadStatusFromString("new") == LeadStatus::New &&
              leadStatusFromString("contacted") == LeadStatus::Contacted &&
              leadStatusFromString("confirmed") == LeadStatus::Confirmed &&
              leadStatusFromString("rejected") == LeadStatus::Rejected &&
              leadStatusFromString("invalid") == LeadStatus::Unknown &&
              leadStatusToString(LeadStatus::Rejected) == "rejected",
          "Преобразование статусов заявок");
    School s(":memory:");
    s.queryForTests("UPDATE tutor_visibility SET hidden=0");
    auto refused = [&](int user, Form form, int code) {
        try {
            s.act(user, form);
        } catch (const Problem& p) {
            return p.code == code;
        }
        return false;
    };
    Form request = {{"action", "apply"},
                    {"tutor", "1"},
                    {"grade", "11"},
                    {"kind", "ege"},
                    {"wish", "После школы"}};
    Form plan = {{"action", "schedule"}, {"id", "1"}, {"day", dateAfter(0)}, {"hour", "17:00"}};
    Form pay = {{"action", "pay"}, {"id", "1"}, {"count", "4"}};
    Form visit = {{"action", "visit"}, {"id", "1"}};
    s.act(101, request);
    check(s.oneForTests("SELECT status FROM journal")[0] == "waiting",
          "Заявка ждёт администратора");
    check(refused(101, request, 409), "Повторная заявка отклонена");
    check(refused(101, plan, 403), "Ученик не назначает время");
    s.act(200, plan);
    check(refused(1, visit, 409), "Нельзя списать неоплаченный урок");
    s.act(200, pay);
    check(s.oneForTests("SELECT amount FROM payments")[0] == "3000",
          "4 групповых занятия по 750 рублей");
    check(refused(200, pay, 409), "Повторный платёж отклонён");
    check(refused(2, visit, 403), "Чужой репетитор не меняет посещение");
    s.act(1, visit);
    check(refused(1, visit, 409) && s.oneForTests("SELECT balance FROM journal")[0] == "3",
          "Списан ровно один урок");
    request["tutor"] = "3";
    check(refused(101, request, 400), "Группа по английскому недоступна");
    request["kind"] = "single";
    request["grade"] = "0";
    check(refused(101, request, 400), "Нулевой класс отклонён");
    request["grade"] = "1";
    s.act(101, request);
    plan["id"] = "2";
    check(refused(200, plan, 409), "Пересечение по ученику отклонено");
    plan["hour"] = "18:00";
    s.act(200, plan);
    pay["id"] = "2";
    pay["count"] = "1";
    s.act(200, pay);
    s.act(3, {{"action", "miss"}, {"id", "2"}});
    check(s.oneForTests("SELECT amount,left_count FROM credits WHERE tutor=3") == Row{"1000", "1"},
          "Разовый урок стоит 1000, пропуск без списания");
    s.act(102, request);
    plan["id"] = "3";
    check(refused(200, plan, 409), "Пересечение по репетитору отклонено");
    s.act(102, {{"action", "cancel"}, {"id", "3"}});
    check(s.oneForTests("SELECT status FROM applications WHERE id=3")[0] == "cancelled",
          "Отмена сохранена");
    request["kind"] = "oge";
    request["tutor"] = "2";
    request["grade"] = "9";
    for (int n = 1; n <= 6; ++n) {
        s.act(200, {{"action", "newstudent"}, {"name", "Тест"}, {"grade", "9"}});
        s.act(200 + n, request);
        plan["id"] = to_string(3 + n);
        if (n <= 5)
            s.act(200, plan);
        else
            check(refused(200, plan, 409), "Пятое место доступно, шестое отклонено");
    }
    check(s.oneForTests("SELECT COUNT(*) FROM applications WHERE status='confirmed'")[0] == "5",
          "После отказа в группе пять учеников");
    cout << "Базовые проверки пройдены." << endl;
    int result = runOrmTests();
    if (result == 0)
        result = runBookingTests();
    if (result == 0)
        result = runAuthTests();
    if (result == 0)
        result = runTeachingTests();
    if (result == 0)
        result = runCatalogTests();
    if (result == 0)
        cout << "Все проверки пройдены." << endl;
    return result;
}
