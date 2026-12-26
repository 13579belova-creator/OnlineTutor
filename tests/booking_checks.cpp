#include "school.hpp"
#include <iostream>
#include <stdexcept>
#include <cstdio>
#include <thread>
#include <atomic>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <sstream>
using namespace std;

static void check(bool passed, const string& title) {
    if (!passed)
        throw runtime_error("FAIL: " + title);
    cout << "OK  " << title << endl;
}
int runBookingTests() {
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
    string day = dateAfter(2);
    s.act(8, {{"action", "addslot"}, {"day", day}, {"hour", "20:00"}});
    string slot = s.freeSlots("8")[0][0];
    Form lead = {{"action", "inquire"},
                 {"name", "Тестовый родитель"},
                 {"phone", "+7 (900) 000-00-01"},
                 {"goal", "Биология: подготовка к экзамену"},
                 {"tutor", "8"},
                 {"slot", slot}};
    s.act(0, lead);
    check(s.oneForTests("SELECT name,phone,goal,tutor,requested_day,requested_hour FROM leads") ==
              Row{"Тестовый родитель", "79000000001", "Биология: подготовка к экзамену", "8", day,
                  "20:00"},
          "Публичная заявка связывает контакт, цель, преподавателя и час");
    s.act(0, lead);
    check(s.oneForTests("SELECT count(*) FROM leads")[0] == "1",
          "Точная повторная отправка не создаёт дубликат");
    check(s.freeSlots("8").size() == 1, "Заявка сама по себе не бронирует время");
    Form invalid = lead;
    invalid["tutor"] = "1";
    check(refused(0, invalid, 400), "Нельзя подменить преподавателя выбранного часа");
    invalid = lead;
    invalid["phone"] = "abc";
    check(refused(0, invalid, 400), "Сервер отклоняет неверный телефон");
    invalid = lead;
    invalid["goal"] = "   ";
    check(refused(0, invalid, 400), "Сервер отклоняет пустую цель");
    check(refused(0, {{"action", "hidetutor"}, {"tutor", "8"}}, 403),
          "Посетитель не удаляет преподавателя");
    check(refused(101, {{"action", "addslot"}, {"day", day}, {"hour", "20:00"}}, 403),
          "Ученик не публикует свободные часы");
    check(refused(1, {{"action", "removeslot"}, {"id", slot}}, 403),
          "Преподаватель не удаляет чужой час");
    lead["name"] = "Другой родитель";
    lead["phone"] = "79000000002";
    s.act(0, lead);
    Form confirm = {{"action", "confirmlead"}, {"id", "1"}, {"slot", slot}, {"student", "101"}};
    check(refused(8, confirm, 403), "Подтвердить заявку может только администратор");
    s.act(200, confirm);
    check(s.oneForTests("SELECT lead,tutor,student,day,hour FROM trial_lessons") ==
                  Row{"1", "8", "101", day, "20:00"} &&
              s.freeSlots("8").empty(),
          "Подтверждённое пробное связано с учеником и закрывает час");
    confirm["id"] = "2";
    check(refused(200, confirm, 409) &&
              s.oneForTests("SELECT count(*) FROM trial_lessons")[0] == "1" &&
              s.oneForTests("SELECT status FROM leads WHERE id=2")[0] == "new",
          "Второе подтверждение того же часа отклонено без частичной записи");
    check(refused(0, lead, 409), "Устаревшая форма не принимает заявку на занятый час");
    check(refused(8, {{"action", "removeslot"}, {"id", slot}}, 409),
          "Нельзя удалить час назначенного занятия");
    s.act(200, {{"action", "hidetutor"}, {"tutor", "8"}});
    check(refused(0, lead, 404) && s.oneForTests("SELECT count(*) FROM trial_lessons")[0] == "1",
          "Удаление из каталога сохраняет историю и закрывает новые заявки");
    s.act(200, {{"action", "restoretutor"}, {"tutor", "8"}});
    s.act(200, {{"action", "canceltrial"}, {"id", "1"}});
    check(s.freeSlots("8").size() == 1, "Отмена пробного освобождает опубликованный час");
    s.act(8, {{"action", "removeslot"}, {"id", slot}});
    check(s.oneForTests(
              "SELECT requested_day,requested_hour,ifnull(slot,'') FROM leads WHERE id=1") ==
              Row{day, "20:00", ""},
          "Удаление свободного часа сохраняет пожелание в старой заявке");
    s.act(0, {{"action", "inquire"},
              {"name", "Без выбора"},
              {"phone", "79000000003"},
              {"goal", "Нужен подбор преподавателя"}});
    string general = s.oneForTests("SELECT max(id) FROM leads")[0];
    s.act(1, {{"action", "addslot"}, {"day", day}, {"hour", "19:00"}});
    string mathSlot = s.freeSlots("1")[0][0];
    s.act(200, {{"action", "confirmlead"}, {"id", general}, {"slot", mathSlot}});
    check(s.oneForTests("SELECT tutor,ifnull(student,'') FROM trial_lessons WHERE lead=?",
                        {general}) == Row{"1", ""},
          "Администратор подбирает преподавателя по общей заявке без фиктивного аккаунта");
    s.act(2, {{"action", "addslot"}, {"day", day}, {"hour", "19:00"}});
    s.act(0, {{"action", "inquire"},
              {"name", "Конфликт ученика"},
              {"phone", "79000000004"},
              {"goal", "Физика"},
              {"tutor", "2"}});
    string next = s.oneForTests("SELECT max(id) FROM leads")[0];
    s.queryForTests("UPDATE trial_lessons SET student=101 WHERE lead=?", {general});
    check(refused(200,
                  {{"action", "confirmlead"},
                   {"id", next},
                   {"slot", s.freeSlots("2")[0][0]},
                   {"student", "101"}},
                  409),
          "Конфликт ученика проверяется между пробными занятиями");
    s.act(1, {{"action", "monthslots"},
              {"month", day.substr(0, 7)},
              {"w0", "1"},
              {"w1", "1"},
              {"w2", "1"},
              {"w3", "1"},
              {"w4", "1"},
              {"w5", "1"},
              {"w6", "1"},
              {"h10", "1"}});
    string count =
        s.oneForTests("SELECT count(*) FROM availability WHERE tutor=1 AND hour='10:00'")[0];
    s.act(1, {{"action", "monthslots"},
              {"month", day.substr(0, 7)},
              {"w0", "1"},
              {"w1", "1"},
              {"w2", "1"},
              {"w3", "1"},
              {"w4", "1"},
              {"w5", "1"},
              {"w6", "1"},
              {"h10", "1"}});
    check(integer(count) > 0 &&
              s.oneForTests(
                  "SELECT count(*) FROM availability WHERE tutor=1 AND hour='10:00'")[0] == count,
          "Публикация часов на месяц повторяется без дубликатов");
    check(refused(1, {{"action", "monthslots"}, {"month", day.substr(0, 7)}}, 400),
          "Пустой шаблон месяца отклонён");
    check(refused(1, {{"action", "addslot"}, {"day", dateAfter(181)}, {"hour", "10:00"}}, 400),
          "Дата за пределами горизонта отклонена");
    check(refused(1, {{"action", "addslot"}, {"day", day}, {"hour", "22:00"}}, 400),
          "Граница рабочего времени проверяется на сервере");
    s.act(200, {{"action", "hidetutor"}, {"tutor", "2"}});
    s.act(1, {{"action", "addslot"}, {"day", day}, {"hour", "18:00"}});
    string replacement = s.oneForTests(
        "SELECT id FROM availability WHERE tutor=1 AND day=? AND hour='18:00'", {day})[0];
    s.act(200,
          {{"action", "confirmlead"}, {"id", next}, {"slot", replacement}, {"subject_id", "1"}});
    check(s.oneForTests("SELECT tutor FROM trial_lessons WHERE lead=?", {next})[0] == "1",
          "Заявку удалённого преподавателя можно переназначить другому");

    {
        School half(":memory:");
        half.queryForTests("UPDATE tutor_visibility SET hidden=0");
        half.act(8, {{"action", "addslot"}, {"day", day}, {"hour", "20:00"}});
        half.act(8, {{"action", "addslot"}, {"day", day}, {"hour", "20:30"}});
        string firstSlot = half.freeSlots("8")[0][0];
        string adjacent = half.freeSlots("8")[1][0];
        half.act(0, {{"action", "inquire"},
                     {"name", "Первое пробное"},
                     {"phone", "79000000021"},
                     {"goal", "Биология"},
                     {"tutor", "8"},
                     {"slot", firstSlot}});
        half.act(200,
                 {{"action", "confirmlead"}, {"id", "1"}, {"slot", firstSlot}, {"student", "101"}});
        check(half.oneForTests("SELECT duration_minutes FROM trial_lessons")[0] == "30" &&
                  half.oneForTests("SELECT count(*) FROM payments")[0] == "0",
              "Новое пробное длится 30 минут и не требует платежа");
        check(half.freeSlots("8").size() == 1 && half.freeSlots("8")[0][2] == "20:30",
              "Граница: после пробного 20:00–20:30 следующий получас свободен");
        half.act(0, {{"action", "inquire"},
                     {"name", "Второе пробное"},
                     {"phone", "79000000022"},
                     {"goal", "Биология"},
                     {"tutor", "8"},
                     {"slot", adjacent}});
        half.act(200,
                 {{"action", "confirmlead"}, {"id", "2"}, {"slot", adjacent}, {"student", "101"}});
        check(half.oneForTests("SELECT count(*) FROM trial_lessons")[0] == "2",
              "Два соседних пробных одного ученика допускаются без пересечения");
        half.act(101, {{"action", "apply"},
                       {"tutor", "8"},
                       {"grade", "10"},
                       {"kind", "single"},
                       {"wish", "Обычный урок"}});
        bool overlap = false;
        try {
            half.act(200, {{"action", "schedule"}, {"id", "1"}, {"day", day}, {"hour", "20:00"}});
        } catch (const Problem& p) {
            overlap = p.code == 409;
        }
        check(overlap, "Обычный часовой урок не пересекается с получасовым пробным");
        half.act(101, {{"action", "apply"},
                       {"tutor", "1"},
                       {"grade", "10"},
                       {"kind", "single"},
                       {"wish", "Математика"}});
        half.act(200, {{"action", "schedule"}, {"id", "2"}, {"day", day}, {"hour", "10:00"}});
        half.act(1, {{"action", "addslot"}, {"day", day}, {"hour", "10:30"}});
        half.act(1, {{"action", "addslot"}, {"day", day}, {"hour", "11:00"}});
        check(half.freeSlots("1").size() == 1 && half.freeSlots("1")[0][2] == "11:00",
              "Часовой урок закрывает оба получаса, граница 11:00 остаётся свободной");
    }
    // Two independent connections compete for one slot in an isolated temporary database.
    struct TempDirectory {
        filesystem::path path;
        TempDirectory() {
            string stamp = to_string(chrono::steady_clock::now().time_since_epoch().count());
            for (int n = 0; n < 100; ++n) {
                path = filesystem::temp_directory_path() /
                       ("gokiddy-check-" + stamp + "-" + to_string(n));
                if (filesystem::create_directory(path))
                    return;
            }
            throw runtime_error("Cannot create isolated test directory");
        }
        ~TempDirectory() {
            error_code ec;
            filesystem::remove_all(path, ec);
        }
    } temp;
    string file = (temp.path / "test.db").u8string();
    {
        School first(file.c_str()), second(file.c_str());
        first.queryForTests("UPDATE tutor_visibility SET hidden=0");
        first.act(8, {{"action", "addslot"}, {"day", day}, {"hour", "20:00"}});
        string chosen = first.freeSlots("8")[0][0];
        first.act(0, {{"action", "inquire"},
                      {"name", "Первый тест"},
                      {"phone", "79000000011"},
                      {"goal", "Биология"}});
        first.act(0, {{"action", "inquire"},
                      {"name", "Второй тест"},
                      {"phone", "79000000012"},
                      {"goal", "Биология"}});
        atomic<int> ready{0}, success{0}, conflict{0}, unexpected{0};
        auto assign = [&](School& db, const string& leadId) {
            ++ready;
            while (ready.load() < 2)
                this_thread::yield();
            try {
                db.act(200, {{"action", "confirmlead"}, {"id", leadId}, {"slot", chosen}});
                ++success;
            } catch (const Problem& p) {
                if (p.code == 409)
                    ++conflict;
                else
                    ++unexpected;
            } catch (...) {
                ++unexpected;
            }
        };
        thread a(assign, ref(first), "1"), b(assign, ref(second), "2");
        a.join();
        b.join();
        check(
            success == 1 && conflict == 1 && unexpected == 0 &&
                first.oneForTests("SELECT count(*) FROM trial_lessons")[0] == "1",
            "Два параллельных подтверждения через разные соединения сохраняют ровно одно занятие");
        first.act(200, {{"action", "hidetutor"}, {"tutor", "8"}});
    }
    {
        School reopened(file.c_str());
        check(reopened.oneForTests("SELECT hidden FROM tutor_visibility WHERE tutor=8")[0] == "1" &&
                  reopened.oneForTests("SELECT count(*) FROM trial_lessons")[0] == "1",
              "Повторная инициализация сохраняет удаление преподавателя и историю пробного");
    }
    {
        string legacyFile = (temp.path / "legacy.db").u8string();
        sqlite3* db = nullptr;
        if (sqlite3_open(legacyFile.c_str(), &db) != SQLITE_OK)
            throw runtime_error("Cannot create legacy fixture");
        for (const string& script : {string("data/demo.sql"), string("data/001-booking.sql")}) {
            ifstream input(script);
            ostringstream sql;
            sql << input.rdbuf();
            if (!input ||
                sqlite3_exec(db, sql.str().c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
                sqlite3_close(db);
                throw runtime_error("Cannot seed legacy fixture");
            }
        }
        string oldCatalog =
            "INSERT INTO subjects(id,title) VALUES(13,'Астрономия'),(14,'ИЗО'),(15,'Музыка'); "
            "INSERT INTO users(id,role,name) VALUES(14,'tutor','Legacy astronomy'); INSERT INTO "
            "tutor_subjects VALUES(14,13,1,'Legacy');";
        if (sqlite3_exec(db, oldCatalog.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
            sqlite3_close(db);
            throw runtime_error("Cannot seed legacy catalog");
        }
        string seed = "INSERT INTO leads(id,name,phone,goal,status) "
                      "VALUES(1,'Legacy','79000000024','Test','confirmed'); INSERT INTO "
                      "trial_lessons(lead,tutor,day,hour) VALUES(1,8,'" +
                      day + "','20:00');";
        if (sqlite3_exec(db, seed.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
            sqlite3_close(db);
            throw runtime_error("Cannot seed legacy appointment");
        }
        sqlite3_close(db);
        School migrated(legacyFile.c_str());
        migrated.queryForTests("UPDATE tutor_visibility SET hidden=0");
        check(migrated.oneForTests("SELECT duration_minutes FROM trial_lessons")[0] == "60" &&
                  migrated.oneForTests("SELECT count(*) FROM schema_versions")[0] == "7",
              "Миграции сохраняют прежнюю длительность уже созданного пробного");
        check(
            migrated.oneForTests(
                "SELECT count(*) FROM subject_visibility WHERE subject IN (13,14,15) AND hidden=1")
                        [0] == "3" &&
                migrated.oneForTests("SELECT count(*) FROM tutor_subjects WHERE tutor=14")[0] ==
                    "1",
            "Миграция скрывает три лишних предмета старой базы без удаления записей");
        migrated.act(8, {{"action", "addslot"}, {"day", day}, {"hour", "20:30"}});
        check(migrated.freeSlots("8").empty(),
              "Старое 60-минутное пробное после миграции по-прежнему занимает оба получаса");
    }
    cout << "Проверки новой записи пройдены." << endl;
    return 0;
}
