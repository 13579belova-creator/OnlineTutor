#include "school.hpp"
#include <iostream>
#include <stdexcept>
#include <filesystem>
#include <chrono>
using namespace std;
static void check(bool passed, const string& name) {
    if (!passed)
        throw runtime_error("FAIL: " + name);
    cout << "OK  " << name << endl;
}
int runCatalogTests() {
    School s(":memory:");
    check(s.publicTutors().empty(),
          "В новой базе вымышленные репетиторы удалены из публичного каталога");
    s.queryForTests("UPDATE tutor_visibility SET hidden=0");
    auto denied = [&](int user, Form f, int code) {
        try {
            s.act(user, f);
        } catch (const Problem& p) {
            return p.code == code;
        }
        return false;
    };
    for (int user : {0, 101, 8})
        check(denied(user, {{"action", "newsubject"}, {"title", "Логика"}}, 403) &&
                  denied(user, {{"action", "assignsubject"}, {"tutor", "8"}, {"subject_id", "1"}},
                         403) &&
                  denied(user, {{"action", "hidesubject"}, {"subject_id", "1"}}, 403) &&
                  denied(user,
                         {{"action", "edittutor"},
                          {"tutor", "8"},
                          {"name", "Другое имя"},
                          {"years", "1"}},
                         403),
              "Роль " + to_string(user) + " не управляет каталогом прямым вызовом сервера");
    const Form link = {{"action", "attachstudent"}, {"student", "101"}, {"tutor", "8"}};
    check(denied(101, link, 403), "Ученик не может сам привязаться к преподавателю");
    s.act(200, link);
    s.act(200, link);
    check(s.oneForTests(
              "SELECT count(*) FROM student_tutor_links WHERE student=101 AND tutor=8")[0] == "1",
          "Администратор привязывает ученика без дубликатов");
    s.act(200, {{"action", "detachstudent"}, {"student", "101"}, {"tutor", "8"}});
    check(s.oneForTests(
              "SELECT count(*) FROM student_tutor_links WHERE student=101 AND tutor=8")[0] == "0",
          "Администратор может отвязать ученика");
    check(s.queryForTests("SELECT id FROM subjects WHERE title IN ('Астрономия','ИЗО','Музыка')")
              .empty(),
          "В новой базе нет астрономии, ИЗО и музыки");
    s.act(200, {{"action", "newsubject"}, {"title", "  Логика  "}});
    string id = s.oneForTests("SELECT id FROM subjects WHERE title='Логика'")[0];
    check(s.publicTutors(id).empty() &&
              s.oneForTests("SELECT count(*) FROM subjects WHERE id=?", {id})[0] == "1",
          "Предмет без репетитора можно добавить и показать отдельно");
    s.act(200, {{"action", "newsubject"}, {"title", "ЛОГИКА"}});
    check(s.oneForTests("SELECT count(*) FROM subjects WHERE title='Логика'")[0] == "1",
          "Разный регистр русского названия не создаёт дубликат");
    check(denied(200, {{"action", "renamesubject"}, {"subject_id", id}, {"title", "математика"}},
                 409) &&
              denied(200, {{"action", "newsubject"}, {"title", "  "}}, 400),
          "Пустое название и переименование в существующий предмет отклонены");
    s.act(0, {{"action", "inquire"},
              {"name", "Тестовый родитель"},
              {"phone", "79000000071"},
              {"goal", "Нужна логика"},
              {"subject_id", id}});
    check(s.oneForTests("SELECT subject_id,ifnull(tutor,'') FROM leads WHERE id=1") == Row{id, ""},
          "Заявка на пустой предмет сохраняет предмет без вымышленного репетитора");
    s.act(200, {{"action", "assignsubject"}, {"tutor", "8"}, {"subject_id", id}});
    s.act(200, {{"action", "assignsubject"}, {"tutor", "8"}, {"subject_id", "1"}});
    s.act(200, {{"action", "assignsubject"}, {"tutor", "8"}, {"subject_id", "1"}});
    check(s.publicSubjects("8").size() == 3 && s.publicTutors(id).size() == 1 &&
              s.oneForTests(
                  "SELECT count(*) FROM tutor_subject_links WHERE tutor=8 AND subject=1")[0] == "1",
          "Несколько предметов закрепляются за одним репетитором без дубликатов");
    check(s.quotePackage("8", "single", 1, 0, "1").baseRub == 1500 &&
              s.quotePackage("8", "single", 1, 0, id).baseRub == 1000,
          "Цена определяется выбранным предметом преподавателя");
    s.act(8, {{"action", "addslot"}, {"day", dateAfter(2)}, {"hour", "20:00"}});
    string slot = s.freeSlots("8")[0][0];
    s.act(200, {{"action", "confirmlead"},
                {"id", "1"},
                {"slot", slot},
                {"subject_id", id},
                {"student", "101"}});
    check(s.oneForTests("SELECT subject_id FROM trial_lessons WHERE lead=1")[0] == id,
          "Администратор назначает пробное по нужному предмету");
    s.act(200, {{"action", "newpackage"},
                {"operation_key", "catalog-subject"},
                {"student", "101"},
                {"tutor", "8"},
                {"subject_id", id},
                {"format", "single"},
                {"quantity", "5"},
                {"base_rub", "1000"}});
    s.act(200, {{"action", "newlesson"},
                {"student", "101"},
                {"tutor", "8"},
                {"subject_id", "1"},
                {"format", "single"},
                {"day", dateAfter(-1)},
                {"hour", "18:00"},
                {"duration", "60"}});
    check(denied(
              8,
              {{"action", "finishlesson"}, {"id", "1"}, {"result", "completed"}, {"charge", "yes"}},
              409) &&
              s.oneForTests("SELECT remaining FROM subscription_balances")[0] == "5",
          "Абонемент по логике не списывается за математику того же преподавателя");
    s.act(200, {{"action", "newlesson"},
                {"student", "101"},
                {"tutor", "8"},
                {"subject_id", id},
                {"format", "single"},
                {"day", dateAfter(-1)},
                {"hour", "19:00"},
                {"duration", "60"}});
    s.act(200, {{"action", "unassignsubject"}, {"tutor", "8"}, {"subject_id", id}});
    s.act(200, {{"action", "hidesubject"}, {"subject_id", id}});
    s.act(8, {{"action", "finishlesson"}, {"id", "2"}, {"result", "completed"}, {"charge", "yes"}});
    check(s.oneForTests("SELECT remaining FROM subscription_balances")[0] == "4" &&
              s.oneForTests("SELECT subject_id FROM trial_lessons WHERE lead=1")[0] == id,
          "Открепление и скрытие не мешают завершить старое занятие и сохраняют предмет истории");
    check(denied(0,
                 {{"action", "inquire"},
                  {"name", "Тест"},
                  {"phone", "79000000072"},
                  {"goal", "Заявка"},
                  {"subject_id", id}},
                 404),
          "Устаревшая форма не принимает заявку на скрытый предмет");
    s.act(200, {{"action", "newsubject"}, {"title", "логика"}});
    check(s.publicTutors(id).empty() &&
              s.oneForTests("SELECT hidden FROM subject_visibility WHERE subject=?", {id})[0] ==
                  "0",
          "Повторное добавление возвращает прежний предмет без восстановления откреплённых связей");
    s.act(200, {{"action", "assignsubject"}, {"tutor", "8"}, {"subject_id", id}});
    s.act(200, {{"action", "hidetutor"}, {"tutor", "8"}});
    check(s.publicTutors(id).empty() && !s.publicSubjects().empty() &&
              s.oneForTests("SELECT count(*) FROM trial_lessons")[0] == "1",
          "Удаление последнего репетитора оставляет предмет и историю");
    s.act(200, {{"action", "restoretutor"}, {"tutor", "8"}});
    check(s.publicTutors(id).size() == 1, "Возврат репетитора возвращает его активные предметы");
    s.act(200, {{"action", "newtutor"},
                {"name", "Тестовый педагог"},
                {"subject_id", id},
                {"years", "3"},
                {"about", "Тестовое описание"}});
    string tutor = s.oneForTests("SELECT id FROM users WHERE name='Тестовый педагог'")[0];
    check(s.publicTutor(tutor, id)[1] == "Тестовый педагог",
          "Добавленный администратором преподаватель сразу связан с выбранным предметом");
    s.act(200, {{"action", "edittutor"},
                {"tutor", tutor},
                {"name", "Новое имя"},
                {"years", "4"},
                {"about", "Обновлено"}});
    check(s.publicTutor(tutor, id)[1] == "Новое имя",
          "Редактирование карточки применяется в публичном каталоге");
    s.act(200, {{"action", "unassignsubject"}, {"tutor", tutor}, {"subject_id", id}});
    check(s.publicTutors(id).size() == 1,
          "Открепление единственного предмета скрывает только соответствующего преподавателя");

    const unsigned char pixels[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48,
        0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x04, 0x00, 0x00,
        0x00, 0xb5, 0x1c, 0x0c, 0x02, 0x00, 0x00, 0x00, 0x0b, 0x49, 0x44, 0x41, 0x54, 0x78,
        0xda, 0x63, 0xfc, 0xff, 0x1f, 0x00, 0x03, 0x03, 0x02, 0x00, 0xef, 0x9a, 0xd0, 0x1b,
        0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};
    string png(reinterpret_cast<const char*>(pixels), sizeof(pixels));
    Form photographed = {{"action", "newtutor"}, {"name", "Педагог с фотографией"},
                         {"subject_id", "1"},    {"years", "2"},
                         {"about", "Тест"},      {"_photo_bytes", png}};
    check(denied(101, photographed, 403), "Ученик не добавляет преподавателя с фотографией");
    s.act(200, photographed);
    string pictured = s.oneForTests("SELECT id FROM users WHERE name='Педагог с фотографией'")[0];
    Row saved =
        s.oneForTests("SELECT mime,data_base64 FROM tutor_photos WHERE tutor=?", {pictured});
    check(saved[0] == "image/png" && saved[1].rfind("iVBORw0KGgo", 0) == 0 &&
              s.publicTutor(pictured)[1] == "Педагог с фотографией",
          "Фотография сохраняется вместе с новой публичной карточкой");
    Form edit = {{"action", "edittutor"},
                 {"tutor", pictured},
                 {"name", "Педагог с фотографией"},
                 {"years", "3"},
                 {"about", "Обновлено"}};
    s.act(200, edit);
    check(s.oneForTests("SELECT mime,data_base64 FROM tutor_photos WHERE tutor=?", {pictured}) ==
              saved,
          "Редактирование без нового файла сохраняет фотографию");
    Form invalid = edit;
    invalid["_photo_bytes"] = "<svg onload='alert(1)'/>";
    invalid["name"] = "Не сохранять";
    check(denied(200, invalid, 400) && s.publicTutor(pictured)[1] == "Педагог с фотографией" &&
              s.oneForTests("SELECT mime,data_base64 FROM tutor_photos WHERE tutor=?",
                            {pictured}) == saved,
          "SVG отклонён, имя и прежняя фотография не изменились");
    invalid["_photo_bytes"] = string(2 * 1024 * 1024 + 1, 'x');
    check(denied(200, invalid, 413), "Фотография больше двух мегабайт отклонена сервером");
    invalid["_photo_bytes"] = png;
    invalid["_photo_bytes"][16] = 0x01;
    check(denied(200, invalid, 400), "Изображение с чрезмерными размерами отклонено сервером");
    Form badNew = photographed;
    badNew["name"] = "Не создавать";
    badNew["_photo_bytes"] = "not an image";
    check(denied(200, badNew, 400) &&
              s.queryForTests("SELECT id FROM users WHERE name='Не создавать'").empty(),
          "Неверный файл не оставляет частично созданного преподавателя");
    edit["remove_photo"] = "1";
    s.act(200, edit);
    check(s.queryForTests("SELECT tutor FROM tutor_photos WHERE tutor=?", {pictured}).empty(),
          "Администратор может удалить фотографию");
    auto file = filesystem::temp_directory_path() /
                ("catalog-check-" +
                 to_string(chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    struct Cleanup {
        filesystem::path p;
        ~Cleanup() {
            error_code ec;
            filesystem::remove(p, ec);
        }
    } cleanup{file};
    {
        School db(file.u8string().c_str());
        db.act(200, {{"action", "hidesubject"}, {"subject_id", "1"}});
        db.act(200, {{"action", "unassignsubject"}, {"tutor", "8"}, {"subject_id", "7"}});
    }
    {
        School db(file.u8string().c_str());
        check(db.oneForTests("SELECT hidden FROM subject_visibility WHERE subject=1")[0] == "1" &&
                  db.publicSubjects("8").empty(),
              "Перезапуск сохраняет скрытие и открепление, стартовые данные не возвращают их");
    }
    auto photosFile = filesystem::temp_directory_path() /
                      ("photo-check-" +
                       to_string(chrono::steady_clock::now().time_since_epoch().count()) + ".db");
    Cleanup photoCleanup{photosFile};
    {
        School db(photosFile.u8string().c_str());
        db.act(200, photographed);
    }
    {
        School db(photosFile.u8string().c_str());
        string who = db.oneForTests("SELECT id FROM users WHERE name='Педагог с фотографией'")[0];
        check(db.oneForTests("SELECT mime FROM tutor_photos WHERE tutor=?", {who})[0] ==
                      "image/png" &&
                  db.publicTutors().size() == 1,
              "После перезапуска фотография сохраняется, а демонстрационные карточки не "
              "возвращаются");
    }
    {
        School db(":memory:");
        db.queryForTests("UPDATE tutor_visibility SET hidden=0");
        db.act(200, {{"action", "attachstudent"}, {"student", "101"}, {"tutor", "8"}});
        db.queryForTests("INSERT INTO credentials(user,phone,salt,password_hash,iterations) "
                         "VALUES(8,'79000000042','salt','hash',600000)");
        db.queryForTests(
            "INSERT INTO sessions(token_hash,user,expires) VALUES('token',8,9999999999)");
        db.act(200, {{"action", "deletetutor"}, {"tutor", "8"}});
        check(db.queryForTests("SELECT user FROM credentials WHERE user=8").empty() &&
                  db.queryForTests("SELECT user FROM sessions WHERE user=8").empty() &&
                  db.queryForTests("SELECT tutor FROM student_tutor_links WHERE tutor=8").empty(),
              "Удаление преподавателя отзывает вход, сеансы и привязки");
    }
    cout << "Проверки управления каталогом пройдены." << endl;
    return 0;
}
