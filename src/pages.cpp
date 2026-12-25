#include "pages.hpp"
#include "auth.hpp"
#include <sstream>
#include <algorithm>
#include <fstream>
#include <ctime>
using namespace std;

static const string brand = "onlineTutor";
static thread_local string renderCsrf;

static string safe(const string& raw) {
    string out;
    for (char c : raw) {
        if (c == '&')
            out += "&amp;";
        else if (c == '<')
            out += "&lt;";
        else if (c == '>')
            out += "&gt;";
        else if (c == '"')
            out += "&quot;";
        else if (c == '\'')
            out += "&#39;";
        else
            out += c;
    }
    return out;
}

static string top() {
    return "<!doctype html><html lang='ru'><head><meta charset='UTF-8'><meta name='viewport' "
           "content='width=device-width,initial-scale=1'>"
           "<title>" +
           brand +
           " · Онлайн-школа</title><link rel='icon' href='/web/flower.svg?v=mint3'><link "
           "rel='stylesheet' href='/web/style.css?v=mint3'><link rel='stylesheet' "
           "href='/web/redesign.css?v=11'><script defer "
           "src='/web/app.js?v=6'></script></head><body>";
}

static string photo(School& s, int id) {
    auto uploaded =
        s.query("SELECT mime,data_base64 FROM tutor_photos WHERE tutor=?", {to_string(id)});
    if (!uploaded.empty())
        return "<img class='photo uploaded-photo' src='data:" + safe(uploaded[0][0]) + ";base64," +
               safe(uploaded[0][1]) + "' alt='' loading='lazy'>";
    return "<div class='photo placeholder' aria-hidden='true'><svg width='64' height='64' "
           "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.3'><circle "
           "cx='12' cy='8' r='4'/><path d='M4 22v-2a8 8 0 0 1 16 0v2'/></svg></div>";
}
static string photoField(bool editable = false) {
    return string("<label class='photo-upload'>Фотография преподавателя<input type='file' "
                  "name='photo' accept='image/jpeg,image/png' data-photo-input><small "
                  "data-photo-status>JPG или PNG, до 2 МБ и 4096 × 4096 пикселей. Можно добавить "
                  "позже.</small><img class='photo-preview' alt='Предпросмотр фотографии' hidden "
                  "data-photo-preview></label>") +
           (editable ? "<label class='check-photo'><input type='checkbox' name='remove_photo' "
                       "value='1'>Удалить текущую фотографию</label>"
                     : "");
}

static string grades(int chosen) {
    ostringstream h;
    h << "<select name='grade' aria-label='Класс'>";
    for (int i = 1; i <= 11; ++i)
        h << "<option value='" << i << "'" << (i == chosen ? " selected" : "") << ">" << i
          << " класс</option>";
    return h.str() + "</select>";
}

static string beginForm(const string& uid, string id = "", bool upload = false) {
    return string("<form method='post' action='/action'") +
           (upload ? " enctype='multipart/form-data'" : "") +
           "><input type='hidden' name='u' value='" + uid +
           "'>"
           "<input type='hidden' name='id' value='" +
           id + "'><input type='hidden' name='_csrf' value='" + safe(renderCsrf) + "'>";
}

static string controls(const string& uid, const string& role, const Row& a) {
    const ApplicationStatus status = applicationStatusFromString(a[4]);
    ostringstream h;
    h << beginForm(uid, a[0]);
    if (userRoleFromString(role) == UserRole::Admin && status == ApplicationStatus::Waiting) {
        h << "<label>Дата<input required type='date' name='day' min='" << dateAfter(0) << "' max='"
          << dateAfter(60) << "' value='" << dateAfter(1) << "'></label>"
          << "<label>Время<select name='hour'>";
        for (int i = 8; i <= 21; ++i)
            h << "<option>" << (i < 10 ? "0" : "") << i << ":00</option>";
        h << "</select></label><button name='action' value='schedule'>Назначить</button>";
    }
    if (userRoleFromString(role) == UserRole::Admin && status == ApplicationStatus::Confirmed &&
        a[11] == "0") {
        h << "<label>Уже оплачено<select name='count'>";
        for (int n : {1, 4, 8})
            h << "<option value='" << n << "'>" << n << " × " << price(a[3])
              << " ₽ = " << n * price(a[3]) << " ₽</option>";
        h << "</select></label><button name='action' value='pay'>Учесть оплату</button>";
    }
    if (userRoleFromString(role) == UserRole::Tutor && status == ApplicationStatus::Confirmed) {
        if (a[11] != "0")
            h << "<button name='action' value='visit'>Был на уроке · списать 1</button>";
        else
            h << "<small>Ожидается оплата</small>";
        h << "<button class='light' name='action' value='miss'>Пропустил</button>";
    }
    if (userRoleFromString(role) != UserRole::Tutor &&
        (status == ApplicationStatus::Waiting || status == ApplicationStatus::Confirmed))
        h << "<button formnovalidate class='light' name='action' value='cancel'>Отменить</button>";
    return h.str() + "</form>";
}

static string addPeople(School& s, const string& uid) {
    ostringstream h;
    h << "<details class='panel add'><summary>Добавить ученика или преподавателя</summary><div "
         "class='split'>"
      << beginForm(uid)
      << "<h3>Ученик</h3><input required name='name' placeholder='Учебное имя' maxlength='45'>"
      << grades(9) << "<button name='action' value='newstudent'>Добавить ученика</button></form>";
    auto subjects = s.publicSubjects();
    if (subjects.empty())
        h << "<p>Сначала добавьте предмет в разделе «Предметы».</p>";
    else {
        h << beginForm(uid, "", true)
          << "<h3>Преподаватель</h3><label>Имя<input required name='name' "
             "maxlength='45'></label><label>Первый предмет<select name='subject_id' required>";
        for (const Row& x : subjects)
            h << "<option value='" << x[0] << "'>" << safe(x[1]) << "</option>";
        h << "</select></label><label>Стаж, лет<input name='years' type='number' required min='0' "
             "max='80'></label>"
          << "<label>О преподавателе<textarea name='about' maxlength='300'></textarea></label>"
          << photoField()
          << "<small>Другие предметы можно закрепить после добавления.</small><button "
             "name='action' value='newtutor'>Добавить преподавателя</button></form>";
    }
    return h.str() + "</div></details>";
}

static string desk(School& s, const string& uid, const Row& profile) {
    string role = profile[0];
    map<string, string> labels = {{"waiting", "На рассмотрении"},
                                  {"confirmed", "Назначено"},
                                  {"cancelled", "Отменено"},
                                  {"visited", "Посетил"},
                                  {"missed", "Пропуск"}};
    map<string, string> kinds = {
        {"single", "Индивидуально"}, {"oge", "Группа ОГЭ"}, {"ege", "Группа ЕГЭ"}};
    string where = "";
    if (userRoleFromString(role) == UserRole::Student)
        where = " WHERE student=?";
    if (userRoleFromString(role) == UserRole::Tutor)
        where = " WHERE tutor=? AND status IN ('confirmed','visited','missed')";
    Row args = userRoleFromString(role) == UserRole::Admin ? Row{} : Row{uid};
    Rows rows = s.query("SELECT * FROM journal" + where +
                            " ORDER BY CASE status WHEN 'waiting' THEN 0 WHEN 'confirmed' THEN 1 "
                            "ELSE 2 END,day,hour,id DESC",
                        args);
    ostringstream h;
    h << "<h1 class='smallhead'>"
      << (userRoleFromString(role) == UserRole::Admin     ? "Заявки и оплата"
          : userRoleFromString(role) == UserRole::Student ? "Мои занятия"
                                                          : "Мои ученики")
      << "</h1>";
    if (userRoleFromString(role) == UserRole::Admin)
        h << addPeople(s, uid);
    if (rows.empty())
        h << "<div class='panel empty'>Здесь пока нет занятий. <a class='link' href='/?u=" << uid
          << "'>К преподавателям →</a></div>";
    for (const Row& a : rows) {
        string when = a[5].empty() ? "Время не назначено"
                                   : a[5].substr(8) + "." + a[5].substr(5, 2) + "." +
                                         a[5].substr(0, 4) + " · " + a[6];
        h << "<article class='panel lesson'><div><span class='badge " << a[4] << "'>"
          << labels[a[4]] << "</span> <small>№ " << a[0] << "</small>"
          << "<h3>" << safe(a[10]) << " · " << kinds[a[3]] << "</h3><p>" << safe(a[8]) << ", "
          << a[7] << " класс · " << safe(a[9]) << "</p>"
          << "<p class='wish'>«" << safe(a[12]) << "»</p></div>"
          << "<div><strong>" << when << "</strong><p>" << price(a[3])
          << " ₽ за урок</p><p>Остаток занятий <b>" << a[11] << "</b></p></div>"
          << controls(uid, role, a) << "</article>";
    }
    if (userRoleFromString(role) != UserRole::Tutor) {
        Rows money =
            s.query("SELECT u.name,t.name,p.kind,p.quantity,p.amount,p.left_count FROM credits p "
                    "JOIN users u ON u.id=p.student JOIN users t ON t.id=p.tutor" +
                        where + " ORDER BY p.id DESC",
                    args);
        if (!money.empty())
            h << "<h2 class='history'>История оплат</h2>";
        for (const Row& m : money)
            h << "<p class='panel'>" << safe(m[0]) << " · " << safe(m[1]) << " · " << kinds[m[2]]
              << " · " << m[4] << " ₽ · осталось " << m[5] << " из " << m[3] << "</p>";
    }
    return h.str();
}

// Public pages and the new booking workflow. The legacy journal stays below its own tab.
static string url(const string& view, int user = 0, const string& extra = "") {
    return "/?view=" + view + "&amp;u=" + to_string(user) + extra;
}
static string subjectMenuIcon(const string& title) {
    string drawing =
        "<path d='M12 5c-3-2-6-2-9 0v14c3-2 6-2 9 0 3-2 6-2 9 0V5c-3-2-6-2-9 0Zm0 0v14'/>";
    if (title == "Математика")
        drawing = "<path d='M4 6h16M9 6c0 5 0 9-3 12m9-12v10a2 2 0 0 0 2 2h1'/>";
    else if (title == "Английский язык")
        drawing =
            "<circle cx='12' cy='12' r='9'/><path d='M3 12h18M12 3c5 5 5 13 0 18-5-5-5-13 0-18Z'/>";
    else if (title == "Химия")
        drawing = "<path d='M9 3h6m-5 0v6l-5 9a2 2 0 0 0 2 3h10a2 2 0 0 0 2-3l-5-9V3M8 15h8'/>";
    else if (title == "Физика")
        drawing = "<path d='M5 4v9a7 7 0 0 0 14 0V4h-5v9a2 2 0 0 1-4 0V4ZM5 8h5m4 0h5'/>";
    else if (title == "Биология")
        drawing = "<path d='M20 4c-9-1-15 2-15 8a6 6 0 0 0 6 6c6 0 9-5 9-14ZM4 21l11-11'/>";
    else if (title == "Информатика")
        drawing = "<rect x='3' y='4' width='18' height='13' rx='2'/><path d='M1 21h22m-14-4-1 "
                  "4m8-4 1 4'/>";
    else if (title == "История")
        drawing = "<circle cx='12' cy='12' r='9'/><path d='M12 7v5l3 2'/>";
    else if (title == "География")
        drawing = "<circle cx='12' cy='12' r='9'/><path d='m16 8-3 5-5 3 3-5Z'/>";
    return "<svg width='21' height='21' viewBox='0 0 24 24' fill='none' stroke='currentColor' "
           "stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
           "focusable='false'>" +
           drawing + "</svg>";
}
static string headerTutorsMenu(School& s, int user) {
    ostringstream h;
    h << "<details class='tutors-menu'><summary>Репетиторы<svg class='menu-chevron' width='14' "
         "height='14' viewBox='0 0 16 16' fill='none' stroke='currentColor' stroke-width='1.8' "
         "aria-hidden='true'><path d='m4 6 4 4 4-4'/></svg></summary><div "
         "class='tutors-dropdown'><div class='tutors-subjects'>";
    Rows subjects = s.publicSubjects();
    for (const Row& subject : subjects)
        h << "<a class='tutors-subject' href='"
          << url(subject[2] == "0" ? "apply" : "tutors", user,
                 (subject[2] == "0" ? "&amp;subject_id=" : "&amp;subject=") + subject[0])
          << "'>" << subjectMenuIcon(subject[1]) << "<span>" << safe(subject[1])
          << (subject[2] == "0" ? "<small>Подбираем преподавателя</small>" : "") << "</span></a>";
    if (subjects.empty())
        h << "<p class='menu-empty'>Предметы скоро появятся</p>";
    h << "</div><div class='tutors-menu-footer'><a class='all-subjects' href='"
      << url("subjects", user)
      << "'><svg width='20' height='20' viewBox='0 0 24 24' fill='currentColor' "
         "aria-hidden='true'><rect x='3' y='3' width='7' height='7' rx='2'/><rect x='14' y='3' "
         "width='7' height='7' rx='2'/><rect x='3' y='14' width='7' height='7' rx='2'/><rect "
         "x='14' y='14' width='7' height='7' rx='2'/></svg>Все предметы</a><a class='all-tutors' "
         "href='"
      << url("tutors", user) << "'>Все репетиторы</a></div></div></details>";
    return h.str();
}
static string when(const string& day, const string& hour) {
    return day.size() == 10 ? day.substr(8) + "." + day.substr(5, 2) + "." + day.substr(0, 4) +
                                  (hour.empty() ? "" : " · " + hour)
                            : "Время не выбрано";
}
static Rows visibleTutors(School& s) { return s.publicTutors(); }
static string teacherCard(School& s, const Row& t, int user, const string& context = "") {
    ostringstream h;
    auto slots = s.freeSlots(t[0]);
    string subjectSuffix = context.empty() ? "" : "&amp;subject_id=" + context;
    int minimum = 1500;
    auto subjects = s.publicSubjects(t[0]);
    if (context.empty()) {
        for (const Row& subject : subjects)
            if (subject[0] != "1" && subject[0] != "2")
                minimum = 1000;
    } else
        minimum = (context == "1" || context == "2") ? 1500 : 1000;
    string rate = ((minimum == 1500 || (context.empty() && subjects.size() > 1)) ? "от " : "") +
                  to_string(minimum) + " ₽";
    h << "<article class='card teacher-card'><a class='portrait' href='"
      << url("tutor", user, "&amp;t=" + t[0] + subjectSuffix) << "'>" << photo(s, integer(t[0]))
      << "<span class='chip'>" << safe(t[2]) << "</span></a>"
      << "<div class='cardtext'><h3>" << safe(t[1])
      << "</h3><p class='meta'>Опыт преподавания: " << t[3] << " лет</p><p>" << safe(t[4]) << "</p>"
      << "<p class='base-price'>" << rate
      << " <small>/ индивидуальное занятие</small></p><div class='cardbottom'><small>"
      << (slots.empty() ? "Время подберёт администратор" : "Есть свободные часы")
      << "</small><a class='link' href='" << url("tutor", user, "&amp;t=" + t[0] + subjectSuffix)
      << "'>Подробнее ↗</a></div></div></article>";
    return h.str();
}
static string inquiryForm(int user, const string& tutor = "", const string& slot = "",
                          const string& subject = "") {
    return beginForm(to_string(user)) + "<input type='hidden' name='tutor' value='" + safe(tutor) +
           "'><input type='hidden' name='slot' value='" + safe(slot) +
           "'><input type='hidden' name='subject_id' value='" + safe(subject) +
           "'>"
           "<label>Ваше имя<input name='name' autocomplete='name' maxlength='60' required "
           "placeholder='Как к вам обращаться'></label>"
           "<label>Телефон<input type='tel' name='phone' autocomplete='tel' maxlength='40' "
           "required placeholder='+7 (___) ___-__-__'></label>"
           "<label>Цель занятий<textarea name='goal' required maxlength='1000' "
           "placeholder='Например, разобраться с биологией и подготовиться к "
           "экзамену'></textarea></label>"
           "<p class='form-note'>Администратор свяжется с вами и согласует занятие. Выбор часа — "
           "пожелание, а не подтверждённая запись.</p>"
           "<button name='action' value='inquire'>Оставить заявку ↗</button></form>";
}
static string contactLinks() {
    ifstream input("data/contacts.txt");
    string telegram, vk, phone;
    getline(input, telegram);
    getline(input, vk);
    getline(input, phone);
    for (string* value : {&telegram, &vk, &phone})
        if (!value->empty() && value->back() == '\r')
            value->pop_back();
    auto link = [](const string& value, const string& prefix, const string& title) {
        if (value.rfind(prefix, 0) != 0)
            return string("<button type='button' disabled>") + title + "</button>";
        return string("<a class='social-button' target='_blank' rel='noopener noreferrer' href='") +
               safe(value) + "'>" + title + "</a>";
    };
    string digits;
    for (unsigned char c : phone)
        if (c >= '0' && c <= '9')
            digits += char(c);
    if (digits.size() == 11 && digits[0] == '8')
        digits[0] = '7';
    string telephone = digits.size() >= 10 && digits.size() <= 15
                           ? "<a class='contact-phone' href='tel:+" + digits +
                                 "'><span>Телефон</span><strong>" + safe(phone) + "</strong></a>"
                           : "";
    return "<div class='contact-options'>" + telephone + "<div class='social-links'>" +
           link(telegram, "https://t.me/", "Telegram") +
           link(vk, vk.rfind("https://vk.ru/", 0) == 0 ? "https://vk.ru/" : "https://vk.com/",
                "ВКонтакте") +
           "</div></div>";
}
static string directContacts() {
    return "<aside class='direct-contacts'><h3>Обсудим лично</h3><p>Позвоните или напишите — "
           "поможем выбрать занятия и ответим на вопросы.</p>" +
           contactLinks() + "</aside>";
}
static string contactsDialog() {
    return "<dialog id='contacts-dialog' class='contacts-dialog' "
           "aria-labelledby='contacts-title'><button type='button' class='contacts-close light' "
           "data-close-contacts aria-label='Закрыть контакты'>×</button><h2 "
           "id='contacts-title'>Контакты школы</h2><p>Позвоните или напишите — обсудим занятия и "
           "подберём преподавателя.</p>" +
           contactLinks() + "</dialog>";
}

static string contactPanel(int user) {
    return "<section class='consultation-block'><div class='consultation-form'><span "
           "class='eyebrow'>ПОДБЕРЁМ ПРЕПОДАВАТЕЛЯ ПОД ВАШУ ЦЕЛЬ</span><h2>Начнём со "
           "знакомства?</h2>" +
           inquiryForm(user) + "</div>" + directContacts() + "</section>";
}
static string bookingDialog(int user) {
    return "<dialog id='booking-dialog'><button class='dialog-close light' type='button' "
           "data-close aria-label='Закрыть'>×</button><div class='panel'><span "
           "class='eyebrow'>ПЕРВЫЙ ШАГ</span><h2>Оставьте заявку</h2><p data-choice></p>" +
           inquiryForm(user) + "</div></dialog>";
}
static string subscriptionNote() {
    return "<section class='section-block subscription-highlight' "
           "aria-labelledby='subscription-title'><span class='eyebrow'>АБОНЕМЕНТЫ</span><h2 "
           "id='subscription-title'>Больше занятий —<br>ниже стоимость</h2><p "
           "class='subscription-lead'>Выберите удобное количество занятий и получите скидку на их "
           "базовую стоимость.</p>"
           "<div class='subscription-options'><article class='subscription-option'><span>5 "
           "занятий</span><strong>−5%</strong><p>скидка на занятия</p></article><article "
           "class='subscription-option'><span>10 занятий</span><strong>−10%</strong><p>скидка на "
           "занятия</p></article><article class='subscription-option'><span>15 "
           "занятий</span><strong>−15%</strong><p>скидка на занятия</p></article></div>"
           "<p class='subscription-caption'>Без срока действия. Абонемент закрепляется за учеником "
           "и преподавателем.</p>"
           "<details class='subscription-note'><summary>Все цены и условия</summary><p>5 занятий — "
           "скидка 5%, 10 занятий — 10%, 15 занятий — 15%. Скидки действуют на индивидуальные и "
           "групповые занятия. Абонемент закрепляется за учеником и преподавателем, срок "
           "использования не ограничен. Индивидуальные математика и физика — от 1500 ₽, остальные "
           "предметы — 1000 ₽, олимпиадная подготовка — от 2000 ₽, группы — от 750 ₽ за ученика. "
           "При отмене менее чем за 2 часа занятие списывается; ровно за 2 часа или раньше — нет. "
           "Репетитор фиксирует решение о списании.</p></details></section>";
}
static string teacherPricing(School& s, const Row& tutor) {
    ostringstream h;
    bool flexible = tutor[5] == "1" || tutor[5] == "2";
    h << "<details class='subscription-note'><summary>Стоимость и "
         "абонементы</summary><p>Индивидуальное занятие — "
      << (flexible ? "от 1500 ₽" : "1000 ₽")
      << ". Бесплатное пробное — 30 минут.</p><div class='table-scroll'><table class='weekly-table "
         "price-table'><thead><tr><th>Занятий</th><th>Скидка</th><th>Стоимость"
      << (flexible ? " от" : "") << "</th></tr></thead><tbody>";
    for (int count : {5, 10, 15}) {
        auto q = s.quotePackage(tutor[0], "single", count, 0, tutor[5]);
        h << "<tr><td>" << count << "</td><td>" << q.discount << "%</td><td>"
          << money(q.totalKopecks) << "</td></tr>";
    }
    h << "</tbody></table></div><p>Расчёт для индивидуальных занятий по базовой цене. Если цена "
         "указана «от», окончательную стоимость согласует администратор. Абонемент без срока "
         "действия, закреплён за учеником и преподавателем.</p><p>Отмена менее чем за 2 часа — со "
         "списанием. Ровно за 2 часа или раньше — без списания; решение фиксирует "
         "преподаватель.</p></details>";
    return h.str();
}
static string publicHome(School&, int user) {
    ostringstream h;
    h << "<section class='landing-hero'><div><h1>Учись спокойно,<br>понимай <em>больше</em></h1>"
      << "<p>Школьные предметы, подготовка к ОГЭ и ЕГЭ. Подбираем преподавателя и строим программу "
         "под цели вашего ребёнка — от текущих тем до экзамена.</p><div class='actions'><a "
         "class='link' href='"
      << url("apply", user) << "'>Бесплатное пробное занятие</a><a class='text-link' href='"
      << url("tutors", user) << "'>Наши репетиторы</a></div>"
      << "<div class='hero-tags'><span>Любой школьный класс</span><span>Онлайн</span><span>План "
         "под вашу цель</span></div></div>"
      << "<div class='hero-art'><img class='hero-flower' src='/web/flower.svg' alt=''><div "
         "class='art-label'>Лёгкий<br><strong>путь к знаниям</strong></div><img class='study-art' "
         "src='/web/study.svg' alt='Иллюстрация учёбы'><span class='art-sticker'>С поддержкой на "
         "каждом шаге ✳</span></div></section>";
    h << "<section class='section-block'><div class='sectionhead'><div><span class='eyebrow'>НАША "
         "СИСТЕМА ПОДГОТОВКИ</span><h2>План, практика<br>и поддержка.</h2></div><p "
         "class='section-aside'>Помогаем ребёнку учиться уверенно<br>и без лишнего "
         "напряжения.</p></div><div class='system-grid'>"
      << "<article class='system-card'><span class='system-icon'><svg width='26' height='26' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.6' "
         "stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
         "focusable='false'><circle cx='12' cy='12' r='8'/><circle cx='12' cy='12' r='4'/><circle "
         "cx='12' cy='12' r='1' fill='currentColor' stroke='none'/></svg></span><h3>План под вашу "
         "цель</h3><p>Повысить успеваемость или подготовиться к экзамену — преподаватель "
         "составляет программу под задачу ученика.</p></article>"
      << "<article class='system-card'><span class='system-icon'><svg width='26' height='26' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.6' "
         "stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
         "focusable='false'><rect x='4' y='5' width='16' height='16' rx='3'/><path d='M8 "
         "3v4m8-4v4M4 10h16M8 15h.01M12 15h.01M16 15h.01'/></svg></span><h3>От двух занятий в "
         "неделю</h3><p>Регулярно разбираем темы и закрепляем знания. Удобное расписание "
         "согласуете с преподавателем.</p></article>"
      << "<article class='system-card'><span class='system-icon'><svg width='26' height='26' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.6' "
         "stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
         "focusable='false'><rect x='5' y='3' width='14' height='18' rx='2'/><path d='M9 "
         "3v18m3-13h4m-4 4h4m-4 4h3'/></svg></span><h3>Домашние задания</h3><p>Практика после "
         "занятий и помощь со школьными заданиями. Преподаватель проверяет работу и объясняет "
         "ошибки.</p></article>"
      << "<article class='system-card'><span class='system-icon'><svg width='26' height='26' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.6' "
         "stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
         "focusable='false'><rect x='4' y='4' width='16' height='16' rx='3'/><path d='m8 12 3 3 "
         "5-6'/></svg></span><h3>Проверки знаний</h3><p>Отслеживаем продвижение. В группах каждый "
         "месяц проводим пробный экзамен. Если прогресса нет, корректируем программу.</p></article>"
      << "<article class='system-card'><span class='system-icon'><svg width='26' height='26' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.6' "
         "stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
         "focusable='false'><path d='M20 11a7 7 0 0 1-7 7H7l-4 3V7a3 3 0 0 1 3-3h11a3 3 0 0 1 3 "
         "3Z'/><path d='M7 9h9m-9 4h6'/></svg></span><h3>Преподаватель на связи</h3><p>Репетитор "
         "помогает с вопросами и поддерживает между занятиями. Учитываем темп и состояние "
         "ребёнка.</p></article>"
      << "<article class='system-card'><span class='system-icon'><svg width='26' height='26' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.6' "
         "stroke-linecap='round' stroke-linejoin='round' aria-hidden='true' "
         "focusable='false'><path d='M4 3v17h17M8 15v-4m5 4V7m5 8v-6'/></svg></span><h3>Обратная "
         "связь родителям</h3><p>Каждый месяц рассказываем об успехах и сложностях ребёнка и даём "
         "рекомендации для дальнейшей работы.</p></article></div></section>";
    h << "<section class='section-block'><div class='sectionhead'><div><span "
         "class='eyebrow'>ФОРМАТЫ ОБУЧЕНИЯ</span><h2>Как удобно<br>вашему ребёнку.</h2></div><a "
         "class='text-link' href='"
      << url("exams", user)
      << "'>О подготовке к ОГЭ и ЕГЭ ↗</a></div><div class='learning-formats'><article "
         "class='feature mint'><h3>Индивидуальные занятия</h3><p>По всем школьным предметам, для "
         "любого класса. В том числе английский и разговорная практика для школьников.</p><a "
         "class='text-link' href='"
      << url("tutors", user)
      << "'>Выбрать репетитора ↗</a></article><article class='feature lilac'><h3>Подготовка в "
         "группе</h3><p>Математика и физика для ОГЭ и ЕГЭ. Регулярные занятия, домашние задания и "
         "ежемесячный пробник.</p><a class='text-link' href='"
      << url("apply", user) << "'>Узнать о группе ↗</a></article></div></section>";
    h << "<section class='section-block trial-intro'><div><span class='eyebrow'>30 МИНУТ, ЧТОБЫ "
         "ПОЗНАКОМИТЬСЯ</span><h2>Бесплатное<br>пробное занятие</h2><p>Без оплаты. Познакомимся с "
         "преподавателем, проверим текущие знания и наметим дальнейший план обучения.</p><a "
         "class='link' href='"
      << url("apply", user)
      << "'>Записаться на пробное ↗</a></div><ol><li><b>Знакомство</b><span>Обсудим цель занятий и "
         "ожидания.</span></li><li><b>Небольшая проверка знаний</b><span>Поймём, с каких тем стоит "
         "начать.</span></li><li><b>План обучения</b><span>Наметим программу и обсудим "
         "расписание.</span></li></ol></section>";
    h << "<section class='section-block olympiad-section' aria-labelledby='olympiad-title'><div "
         "class='olympiad-heading'><div><span class='eyebrow'>МАТЕМАТИКА И ФИЗИКА</span><h2 "
         "id='olympiad-title'>Олимпиадная подготовка</h2></div><span class='new-direction'>Новый "
         "раздел</span></div>"
      << "<p class='olympiad-intro'>Это новое направление нашей школы. Начинаем развивать "
         "подготовку к олимпиадам <strong>только по математике и физике</strong>. Программу, "
         "уровень сложности и цели участия обсуждаем индивидуально.</p>"
      << "<div class='olympiad-subjects'><article><h3>Математика</h3><p>Нестандартные задачи по "
         "алгебре, геометрии, комбинаторике и теории чисел. Учимся замечать закономерности, искать "
         "идею решения и понятно записывать "
         "доказательство.</p></article><article><h3>Физика</h3><p>Задачи по механике, тепловым "
         "явлениям и электричеству — с учётом класса и знаний ученика. Учимся строить физическую "
         "модель, объяснять допущения и проверять результат.</p></article></div>"
      << "<div class='olympiad-approach'><h3>Как строится подготовка</h3><p>Сначала обсудим класс, "
         "опыт участия и олимпиаду, к которой хочется подготовиться. Начальные задачи помогут "
         "определить текущий уровень. Затем согласуем план: разбор ключевых идей, практика на "
         "задачах разной сложности, самостоятельная работа и обсуждение ошибок. Темп и темы "
         "подбираем под ученика.</p></div>"
      << "<a class='link' href='" << url("apply", user) << "'>Обсудить подготовку</a></section>"
      << subscriptionNote() << contactPanel(user);
    return h.str();
}
static string examsPage(int user) {
    return "<section class='page-intro'><span class='eyebrow'>ЕГЭ И ОГЭ</span><h1>Готовимся к "
           "экзаменам.<br><em>Шаг за шагом.</em></h1><p>Начинаем с цели и текущих знаний. Затем "
           "преподаватель составляет план подготовки, даёт практику и отслеживает "
           "продвижение.</p></section><div class='learning-formats'><article class='feature "
           "mint'><h2>Индивидуально</h2><p>Подготовка по школьным предметам с программой под "
           "уровень и цель ученика.</p></article><article class='feature lilac'><h2>В "
           "группе</h2><p>Математика и физика для ОГЭ и ЕГЭ. От двух занятий в неделю, домашние "
           "задания и ежемесячный пробный экзамен.</p></article></div><section "
           "class='section-block about-school'><div><h2>Видим прогресс.<br>Меняем план,<br>если "
           "нужно.</h2></div><div><p>Преподаватель проверяет задания и остаётся на связи. Раз в "
           "месяц родители получают отчёт об успехах и сложностях, а также "
           "рекомендации.</p><p>Если выбранная программа не даёт результата, корректируем её под "
           "ученика.</p></div></section><section class='contact-banner'><div><span "
           "class='eyebrow'>СНАЧАЛА ПОЗНАКОМИМСЯ</span><h2>Бесплатное пробное занятие<br>на 30 "
           "минут</h2><p>Знакомство, небольшая проверка знаний и план подготовки.</p></div><a "
           "class='link' href='" +
           url("apply", user) + "'>Оставить заявку ↗</a></section>";
}
static string publicCatalog(School& s, int user, Form& f) {
    string subject = f["subject"];
    if (!subject.empty())
        subject = to_string(integer(subject));
    int pageNum = f["p"].empty() ? 1 : integer(f["p"]);
    if (pageNum < 1 || pageNum > 10000)
        throw Problem{400, "Проверьте номер страницы."};
    ostringstream h;
    h << "<section class='page-intro'><span class='eyebrow'>НАША КОМАНДА</span><h1>Найдите "
         "своего<br><em>преподавателя.</em></h1><p>Выберите предмет, познакомьтесь и посмотрите "
         "свободные часы. Или доверьте подбор администратору.</p></section>"
      << "<form class='catalog-filter' action='/'><input type='hidden' name='view' "
         "value='tutors'><input type='hidden' name='u' value='"
      << user << "'><label>Предмет<select name='subject'><option value=''>Все предметы</option>";
    for (const Row& r : s.publicSubjects())
        h << "<option value='" << r[0] << "'" << (subject == r[0] ? " selected" : "") << ">"
          << safe(r[1]) << "</option>";
    h << "</select></label><button>Найти преподавателя</button><a class='text-link' href='"
      << url("apply", user) << "'>Помогите с выбором ↗</a></form>";
    Rows filtered = s.publicTutors(subject);
    h << "<div class='grid'>";
    size_t start = size_t(pageNum - 1) * 6;
    for (size_t i = start; i < min(start + 6, filtered.size()); ++i)
        h << teacherCard(s, filtered[i], user, subject);
    if (start >= filtered.size())
        h << "<div class='panel empty'><h2>Пока никого не нашли</h2><p>Оставьте заявку — "
             "администратор поможет с подбором.</p><a class='link' href='"
          << url("apply", user, subject.empty() ? "" : "&amp;subject_id=" + subject)
          << "'>Оставить заявку</a></div>";
    h << "</div><nav class='pagination' aria-label='Страницы каталога'>";
    for (size_t p = 1; p <= (filtered.size() + 5) / 6; ++p)
        h << "<a class='" << (int(p) == pageNum ? "current" : "") << "' href='"
          << url("tutors", user, "&amp;subject=" + subject + "&amp;p=" + to_string(p)) << "'>" << p
          << "</a>";
    return h.str() + "</nav>";
}
static string tutorDetails(School& s, int user, Form& f) {
    string id = to_string(integer(f["t"]));
    Row t = s.publicTutor(id, f["subject_id"]);
    ostringstream h;
    h << "<a class='back' href='" << url("tutors", user)
      << "'>← Все преподаватели</a><div class='split tutor-detail'><article class='card'><div "
         "class='portrait'>"
      << photo(s, integer(id)) << "<span class='chip'>" << safe(t[2])
      << "</span></div><div class='cardtext'><h1>" << safe(t[1])
      << "</h1><p>Опыт преподавания: " << t[3] << " лет</p><p>" << safe(t[4]) << "</p><p>"
      << ((t[5] == "1" || t[5] == "2") ? "Индивидуальные и групповые занятия"
                                       : "Индивидуальные занятия")
      << "</p></div></article>"
      << "<section class='panel'><span class='eyebrow'>ЗНАКОМСТВО С "
         "ПРЕПОДАВАТЕЛЕМ</span><h2>Выберите удобный час</h2><p>Время указано по часам компьютера "
         "школы. Бесплатное пробное длится 30 минут: знакомство, небольшая проверка знаний и план "
         "обучения. Запись подтвердит администратор.</p>"
      << "<form method='get' class='month-filter'><input type='hidden' name='view' "
         "value='tutor'><input type='hidden' name='u' value='"
      << user << "'><input type='hidden' name='t' value='" << id
      << "'><label>Предмет<select name='subject_id'>";
    for (const Row& subject : s.publicSubjects(id))
        h << "<option value='" << subject[0] << "'" << (subject[0] == t[5] ? " selected" : "")
          << ">" << safe(subject[1]) << "</option>";
    h << "</select></label><label>Месяц<input type='month'  name='month' value='"
      << safe(f["month"]) << "'></label><button class='light'>Показать</button></form>";
    auto slots = s.freeSlots(id, f["month"]);
    string day;
    h << "<div class='availability-public'>";
    for (const Row& slot : slots) {
        if (day != slot[1]) {
            if (!day.empty())
                h << "</div>";
            day = slot[1];
            h << "<h3>" << when(day, "") << "</h3><div class='slot-row'>";
        }
        string label = t[1] + " · " + t[2] + " · " + when(slot[1], slot[2]);
        h << "<a class='time-slot' href='"
          << url("apply", user, "&amp;t=" + id + "&amp;subject_id=" + t[5] + "&amp;slot=" + slot[0])
          << "' data-book data-tutor='" << id << "' data-subject='" << t[5] << "' data-slot='"
          << slot[0] << "' data-label='" << safe(label) << "'>" << slot[2] << "</a>";
    }
    if (!day.empty())
        h << "</div>";
    if (slots.empty())
        h << "<p class='empty compact'>На этот период свободные часы пока не опубликованы. "
             "Оставьте заявку — согласуем удобное время.</p>";
    h << "</div><a class='text-link' href='"
      << url("apply", user, "&amp;t=" + id + "&amp;subject_id=" + t[5])
      << "'>Обсудить другое время ↗</a>" << teacherPricing(s, t) << "</section></div>"
      << bookingDialog(user);
    return h.str();
}
static string applyPage(School& s, int user, Form& f) {
    string tutor, slot, subject = f["subject_id"],
                        choice = "Поможем выбрать преподавателя и согласовать время.";
    if (!subject.empty()) {
        subject = to_string(integer(subject));
        choice = s.one("SELECT title FROM subjects WHERE id=? AND NOT EXISTS(SELECT 1 FROM "
                       "subject_visibility WHERE subject=? AND hidden=1)",
                       {subject, subject})[0];
    }
    if (!f["t"].empty()) {
        tutor = to_string(integer(f["t"]));
        auto t = s.publicTutor(tutor, subject);
        subject = t[5];
        choice = t[1] + " · " + t[2];
    }
    if (!f["slot"].empty()) {
        slot = to_string(integer(f["slot"]));
        Row r = s.one("SELECT tutor,day,hour FROM availability WHERE id=?", {slot});
        if (r[0] != tutor)
            throw Problem{400, "Время не относится к выбранному преподавателю."};
        choice += " · " + when(r[1], r[2]);
    }
    return "<div class='apply-layout'><section class='page-intro'><span class='eyebrow'>ДАВАЙТЕ "
           "ПОЗНАКОМИМСЯ</span><h1>Первый шаг —<br><em>простой.</em></h1><p>Оставьте имя, телефон "
           "и цель занятий. Администратор свяжется с вами, поможет с выбором и согласует "
           "пробное.</p><img src='/web/study.svg' alt=''></section><section "
           "class='panel'><h2>Заявка на занятие</h2><p class='selection-summary'>" +
           safe(choice) + "</p>" + inquiryForm(user, tutor, slot, subject) + directContacts() +
           "</section></div>";
}
static string subjectsPage(School& s, int user) {
    ostringstream h;
    h << "<section class='page-intro'><span class='eyebrow'>НАПРАВЛЕНИЯ</span><h1>Что "
         "будем<br><em>изучать?</em></h1><p>Индивидуальные занятия по всем школьным предметам для "
         "любого класса. Математика и физика — также в группах подготовки к ОГЭ и "
         "ЕГЭ.</p></section><div class='subject-grid'>";
    for (const Row& r : s.publicSubjects())
        h << "<a class='subject-tile' href='"
          << url(r[2] == "0" ? "apply" : "tutors", user,
                 (r[2] == "0" ? "&amp;subject_id=" : "&amp;subject=") + r[0])
          << "'><h3>" << safe(r[1]) << "</h3><span>"
          << (r[2] == "0" ? "Подбираем преподавателя · оставить заявку"
                          : "Репетиторов: " + r[2] + " · выбрать ↗")
          << "</span></a>";
    return h.str() + "</div>";
}
static string formatsPage(int user) {
    return "<section class='page-intro'><span class='eyebrow'>КАК МЫ УЧИМСЯ</span><h1>В вашем "
           "ритме.<br>Под <em>вашу цель.</em></h1><p>Начинаем со знакомства, затем вместе с "
           "преподавателем обсуждаем план и расписание.</p></section>"
           "<div class='feature-grid'><article class='feature mint'><h2>Индивидуально</h2><p>Один "
           "ученик и преподаватель. Доступно по всем представленным "
           "предметам.</p></article><article class='feature lilac'><h2>В группе</h2><p>Занятия по "
           "математике и физике. Подходящую группу и расписание поможет подобрать "
           "администратор.</p></article><article class='feature cream'><h2>Сначала "
           "знакомство</h2><p>Согласуем пробное занятие. Пробное бесплатно и длится 30 минут: "
           "знакомство, небольшая проверка знаний и план обучения.</p></article></div>"
           "<section class='contact-banner'><div><h2>Обсудим ваш план?</h2><p>Расскажите о цели и "
           "удобном времени.</p></div><a class='link' href='" +
           url("apply", user) + "'>Оставить заявку ↗</a></section>";
}
static string authPage(int user, Form& f) {
    bool registration = f["view"] == "register";
    ostringstream h;
    h << "<section class='auth-layout'><div class='page-intro'><span class='eyebrow'>ЛИЧНЫЙ "
         "КАБИНЕТ</span><h1>Всё важное<br><em>под рукой.</em></h1><p>Зарегистрируйтесь или войдите "
         "по телефону и паролю. Заявки и занятия администратор свяжет с вашим кабинетом после "
         "согласования.</p><p>На пробное можно оставить заявку и без "
         "регистрации.</p></div><section class='panel'><h2>"
      << (registration ? "Регистрация" : "Войти") << "</h2>";
    if (!f["_error"].empty())
        h << "<p class='auth-error' role='alert'>" << safe(f["_error"]) << "</p>";
    h << beginForm(to_string(user));
    if (registration)
        h << "<label>Ваше имя<input name='name' required autocomplete='name' "
             "maxlength='60'></label>";
    h << "<label>Телефон<input type='tel' name='phone' autocomplete='tel' required "
         "maxlength='40'></label><label>Пароль<input type='password' name='password' required "
         "autocomplete='"
      << (registration ? "new-password" : "current-password") << "' maxlength='128'"
      << (registration ? " minlength='4'" : "") << "></label>";
    if (registration)
        h << "<small>От 4 до 128 символов. Можно использовать фразу с "
             "пробелами.</small><label>Повторите пароль<input type='password' "
             "name='password_again' autocomplete='new-password' required minlength='4' "
             "maxlength='128'></label>";
    h << "<button name='action' value='" << (registration ? "register" : "login") << "'>"
      << (registration ? "Создать кабинет" : "Войти")
      << "</button></form><p class='auth-switch'><a class='text-link' href='"
      << url(registration ? "login" : "register") << "'>"
      << (registration ? "Уже есть кабинет? Войти" : "Нет кабинета? Зарегистрироваться")
      << "</a></p>";
    if (f["_demo"] == "1")
        h << "<p class='auth-switch'><a class='text-link' href='" << url("demo")
          << "'>Учебные профили для защиты</a></p>";
    return h.str() + "</section></section>";
}
static string tutorRegistrationPage(School& s, int user, Form& f) {
    ostringstream h;
    h << "<section class='auth-layout'><div class='page-intro'><span "
         "class='eyebrow'>ПРИСОЕДИНЯЙТЕСЬ К КОМАНДЕ</span><h1>Учите тому,<br><em>что "
         "любите.</em></h1><p>Станьте репетитором onlineTutor. Можно начать без опыта преподавания "
         "— поможем освоиться и подготовиться к первым занятиям.</p><p>Работайте онлайн, выбирайте "
         "удобное расписание и развивайтесь вместе с командой.</p></div><section "
         "class='panel'><h2>Анкета преподавателя</h2>";
    if (!f["_error"].empty())
        h << "<p class='auth-error' role='alert'>" << safe(f["_error"]) << "</p>";
    h << beginForm(to_string(user))
      << "<label>Имя и фамилия<input name='name' required maxlength='60' "
         "autocomplete='name'></label><label>Предмет<select name='subject_id' required><option "
         "value=''>Выберите предмет</option>";
    for (const Row& subject : s.publicSubjects())
        h << "<option value='" << subject[0] << "'>" << safe(subject[1]) << "</option>";
    h << "</select></label><label>Стаж, лет<input type='number' name='years' min='0' max='80' "
         "value='0' required></label><label>О себе<textarea name='about' "
         "maxlength='1000'></textarea></label><label>Телефон<input type='tel' name='phone' "
         "required maxlength='40' autocomplete='tel'></label><label>Пароль<input type='password' "
         "name='password' required minlength='4' maxlength='128' "
         "autocomplete='new-password'></label><label>Повторите пароль<input type='password' "
         "name='password_again' required minlength='4' maxlength='128' "
         "autocomplete='new-password'></label><button name='action' value='registertutor'>Создать "
         "кабинет преподавателя</button></form><p>Анкета появится в каталоге после проверки "
         "администратором.</p><p><a class='text-link' href='"
      << url("login", user) << "'>Уже есть аккаунт? Войти</a></p></section></section>";
    return h.str();
}
static string demoProfiles(School& s) {
    ostringstream h;
    h << "<section class='page-intro'><span class='eyebrow'>УЧЕБНЫЕ КАБИНЕТЫ</span><h1>Выберите "
         "профиль</h1><p>Локальная демонстрация без паролей. Используйте вымышленные "
         "контакты.</p></section><div class='profile-grid'>";
    map<string, string> role = {
        {"admin", "Администратор"}, {"student", "Ученик"}, {"tutor", "Преподаватель"}};
    for (const Row& r : s.query("SELECT id,name,role FROM users ORDER BY CASE role WHEN 'admin' "
                                "THEN 0 WHEN 'student' THEN 1 ELSE 2 END,id"))
        h << "<a class='profile-tile' href='" << url("desk", integer(r[0])) << "'><small>"
          << role[r[2]] << "</small><strong>" << safe(r[1])
          << "</strong><span>Открыть ↗</span></a>";
    return h.str() + "</div>";
}
static string trialCards(School& s, int user, const string& role) {
    string where = userRoleFromString(role) == UserRole::Admin   ? ""
                   : userRoleFromString(role) == UserRole::Tutor ? " AND t.tutor=?"
                                                                 : " AND t.student=?";
    Rows trials =
        s.query("SELECT t.id,l.name,c.name,s.title,t.day,t.hour,t.status,l.goal,t.duration_minutes "
                "FROM trial_lessons t JOIN leads l ON l.id=t.lead JOIN catalog c ON "
                "c.tutor=t.tutor JOIN subjects s ON s.id=t.subject_id WHERE 1=1" +
                    where + " ORDER BY t.day,t.hour",
                userRoleFromString(role) == UserRole::Admin ? Row{} : Row{to_string(user)});
    ostringstream h;
    if (trials.empty())
        return "<div class='panel empty'><h3>Занятий пока нет</h3><p>После подтверждения "
               "администратором они появятся здесь.</p></div>";
    for (const Row& t : trials) {
        h << "<article class='panel lesson'><div><span class='badge'>Пробное · "
          << (lessonStatusFromString(t[6]) == LessonStatus::Cancelled   ? "отменено"
              : lessonStatusFromString(t[6]) == LessonStatus::Completed ? "завершено"
                                                                        : "назначено")
          << "</span><h3>" << safe(t[3]) << "</h3><p>Контактное лицо: " << safe(t[1])
          << "</p><p>Преподаватель: " << safe(t[2]) << "</p><p>Цель: " << safe(t[7])
          << "</p></div><div><strong>" << when(t[4], t[5]) << "</strong><p>" << t[8]
          << " минут · время по часам школы</p></div>";
        if (userRoleFromString(role) == UserRole::Admin &&
            lessonStatusFromString(t[6]) == LessonStatus::Scheduled)
            h << beginForm(to_string(user), t[0])
              << "<button name='action' value='canceltrial' class='light' data-confirm='Отменить "
                 "пробное занятие?'>Отменить пробное</button></form>";
        h << "</article>";
    }
    return h.str();
}
static string adminLeads(School& s, int user) {
    ostringstream h;
    auto leads = s.query(
        "SELECT "
        "l.id,l.name,l.phone,l.goal,ifnull(c.name,''),ifnull(s.title,''),ifnull(l.requested_day,'')"
        ",ifnull(l.requested_hour,''),l.status,ifnull(l.subject_id,'') FROM leads l LEFT JOIN "
        "catalog c ON c.tutor=l.tutor LEFT JOIN subjects s ON s.id=l.subject_id ORDER BY CASE "
        "l.status WHEN 'new' THEN 0 WHEN 'contacted' THEN 1 ELSE 2 END,l.id DESC");
    if (leads.empty())
        return "<div class='panel empty'><h2>Всё начинается с заявки</h2><p>Заявки из общей формы "
               "и карточек преподавателей появятся здесь.</p></div>";
    auto tutors = visibleTutors(s);
    map<string, string> labels = {{"new", "Новая"},
                                  {"contacted", "Связались"},
                                  {"confirmed", "Пробное назначено"},
                                  {"rejected", "Закрыта"}};
    for (const Row& l : leads) {
        h << "<article class='panel lead-card'><div><span class='badge'>" << labels[l[8]] << " · № "
          << l[0] << "</span><h3>" << safe(l[1]) << "</h3><p class='phone'>+" << safe(l[2])
          << "</p><p class='wish'>" << safe(l[3]) << "</p><p>Пожелание: "
          << (l[4].empty()
                  ? "Подобрать преподавателя" + (l[5].empty() ? string("") : " · " + safe(l[5]))
                  : safe(l[4]) + " · " + safe(l[5]))
          << "</p><p>" << when(l[6], l[7]) << "</p></div>";
        if (leadStatusFromString(l[8]) == LeadStatus::New ||
            leadStatusFromString(l[8]) == LeadStatus::Contacted) {
            h << "<details class='lead-actions'><summary>Обработать заявку</summary>"
              << beginForm(to_string(user), l[0])
              << "<label>Предмет<select name='subject_id' required><option value=''>Выберите "
                 "предмет</option>";
            for (const Row& subject : s.publicSubjects())
                h << "<option value='" << subject[0] << "'"
                  << (subject[0] == l[9] ? " selected" : "") << ">" << safe(subject[1])
                  << "</option>";
            h << "</select></label><label>Согласованное свободное время<select name='slot'><option "
                 "value=''>Выберите преподавателя и час</option>";
            for (const Row& t : tutors)
                for (const Row& a : s.freeSlots(t[0]))
                    h << "<option value='" << a[0] << "'"
                      << (l[4] == t[1] && l[6] == a[1] && l[7] == a[2] ? " selected" : "") << ">"
                      << safe(t[1]) << " · " << when(a[1], a[2]) << "</option>";
            h << "</select></label><label>Связать с кабинетом ученика<select "
                 "name='student'><option value=''>Пока без кабинета</option>";
            for (const Row& student :
                 s.query("SELECT u.id,u.name,ifnull(c.phone,'') FROM users u LEFT JOIN credentials "
                         "c ON c.user=u.id WHERE role='student' ORDER BY name"))
                h << "<option value='" << student[0] << "'>" << "№ " << student[0] << " · "
                  << safe(student[1]) << (student[2].empty() ? "" : " · +" + safe(student[2]))
                  << "</option>";
            h << "</select></label><small>Не связывайте с учеником только по совпадению имени или "
                 "телефона.</small><button name='action' value='confirmlead'>Подтвердить "
                 "пробное</button><button class='light' name='action' "
                 "value='contactlead'>Отметить: связались</button><button class='light' "
                 "name='action' value='rejectlead'>Закрыть заявку</button></form></details>";
        }
        h << "</article>";
    }
    return h.str();
}
static string adminSubjects(School& s, int user) {
    ostringstream h;
    string uid = to_string(user);
    h << "<h2>Предметы</h2><p>Предмет можно показать без репетитора: посетитель оставит заявку на "
         "подбор. Удаление скрывает предмет из публичного каталога. История сохраняется.</p>"
      << beginForm(uid)
      << "<label>Название нового предмета<input name='title' required maxlength='60' "
         "placeholder='Например, биология'></label><button name='action' "
         "value='newsubject'>Добавить предмет</button></form><div class='catalog-management'>";
    for (const Row& subject :
         s.query("SELECT s.id,s.title,ifnull(v.hidden,0) FROM subjects s LEFT JOIN "
                 "subject_visibility v ON v.subject=s.id WHERE NOT EXISTS(SELECT 1 FROM "
                 "retired_subjects r WHERE r.subject=s.id) ORDER BY ifnull(v.hidden,0),s.title")) {
        h << "<article class='panel'><h3>" << safe(subject[1]) << "</h3><p>"
          << (subject[2] == "1" ? "Удалён из каталога" : "На сайте") << "</p>";
        auto tutors = s.query("SELECT u.name,ifnull(v.hidden,0) FROM tutor_subject_links l JOIN "
                              "users u ON u.id=l.tutor LEFT JOIN tutor_visibility v ON "
                              "v.tutor=l.tutor WHERE l.subject=? ORDER BY u.name",
                              {subject[0]});
        if (tutors.empty())
            h << "<p>Репетиторов пока нет — можно принимать заявки на подбор.</p>";
        for (const Row& tutor : tutors)
            h << "<p>" << safe(tutor[0]) << (tutor[1] == "1" ? " · скрыт" : "") << "</p>";
        h << beginForm(uid) << "<input type='hidden' name='subject_id' value='" << subject[0]
          << "'><label>Название<input name='title' required maxlength='60' value='"
          << safe(subject[1])
          << "'></label><button class='light' name='action' value='renamesubject'>Сохранить "
             "название</button></form>"
          << beginForm(uid) << "<input type='hidden' name='subject_id' value='" << subject[0]
          << "'><button class='light' name='action' value='"
          << (subject[2] == "1" ? "restoresubject" : "hidesubject") << "' data-confirm='"
          << (subject[2] == "1" ? "Вернуть предмет на сайт?"
                                : "Убрать предмет с сайта? История занятий сохранится.")
          << "'>" << (subject[2] == "1" ? "Вернуть на сайт" : "Удалить с сайта")
          << "</button></form>";
        h << beginForm(uid) << "<input type='hidden' name='subject_id' value='" << subject[0]
          << "'><button class='light' name='action' value='deletesubject' data-confirm='Удалить "
             "предмет окончательно? История занятий сохранится.'>Удалить "
             "окончательно</button></form>";
        if (subject[2] != "1") {
            auto candidates = s.query(
                "SELECT c.tutor,c.name,ifnull(v.hidden,0) FROM catalog c LEFT JOIN "
                "tutor_visibility v ON v.tutor=c.tutor WHERE NOT EXISTS(SELECT 1 FROM "
                "retired_tutors r WHERE r.tutor=c.tutor) AND NOT EXISTS(SELECT 1 FROM "
                "tutor_subject_links l WHERE l.tutor=c.tutor AND l.subject=?) ORDER BY c.name",
                {subject[0]});
            if (!candidates.empty()) {
                h << beginForm(uid)
                  << "<input type='hidden' name='catalog_from' value='subjects'><input "
                     "type='hidden' name='subject_id' value='"
                  << subject[0] << "'><label>Закрепить репетитора<select name='tutor' required>";
                for (const Row& tutor : candidates)
                    h << "<option value='" << tutor[0] << "'>" << safe(tutor[1])
                      << (tutor[2] == "1" ? " · скрыт" : "") << "</option>";
                h << "</select></label><button name='action' "
                     "value='assignsubject'>Закрепить</button></form>";
            }
        }
        h << "</article>";
    }
    return h.str() + "</div>";
}
static string adminPeople(School& s, int user) {
    ostringstream h;
    string uid = to_string(user);
    h << addPeople(s, uid)
      << "<h2 class='history'>Преподаватели</h2><p class='section-note'>Можно закрепить несколько "
         "предметов. Удаление скрывает карточку и новые заявки; история и назначенные занятия "
         "сохраняются.</p><div class='people-list'>";
    for (const Row& t :
         s.query("SELECT c.tutor,c.name,c.years,c.about,ifnull(v.hidden,0) FROM catalog c LEFT "
                 "JOIN tutor_visibility v ON v.tutor=c.tutor WHERE NOT EXISTS(SELECT 1 FROM "
                 "retired_tutors r WHERE r.tutor=c.tutor) ORDER BY ifnull(v.hidden,0),c.tutor")) {
        auto subjects = s.query("SELECT s.id,s.title,ifnull(v.hidden,0) FROM tutor_subject_links l "
                                "JOIN subjects s ON s.id=l.subject LEFT JOIN subject_visibility v "
                                "ON v.subject=s.id WHERE l.tutor=? ORDER BY s.title",
                                {t[0]});
        h << "<article class='panel tutor-management'><div class='tutor-admin-portrait'>"
          << photo(s, integer(t[0])) << "</div><h3>" << safe(t[1]) << "</h3><p>Кабинет № " << t[0]
          << " · " << (t[4] == "1" ? "Удалён из каталога" : "Активен")
          << "</p><div class='subject-bindings'>";
        if (subjects.empty())
            h << "<p>Нет предметов. Карточка появится на сайте после назначения предмета.</p>";
        for (const Row& subject : subjects)
            h << beginForm(uid) << "<input type='hidden' name='tutor' value='" << t[0]
              << "'><input type='hidden' name='subject_id' value='" << subject[0] << "'><span>"
              << safe(subject[1]) << (subject[2] == "1" ? " · скрыт" : "")
              << "</span><button class='light' name='action' value='unassignsubject' "
                 "data-confirm='Открепить предмет? История занятий "
                 "сохранится.'>Открепить</button></form>";
        h << "</div>";
        auto available = s.query(
            "SELECT s.id,s.title FROM subjects s WHERE NOT EXISTS(SELECT 1 FROM subject_visibility "
            "v WHERE v.subject=s.id AND v.hidden=1) AND NOT EXISTS(SELECT 1 FROM "
            "tutor_subject_links l WHERE l.tutor=? AND l.subject=s.id) ORDER BY s.title",
            {t[0]});
        if (!available.empty()) {
            h << beginForm(uid) << "<input type='hidden' name='tutor' value='" << t[0]
              << "'><label>Ещё один предмет<select name='subject_id' required>";
            for (const Row& subject : available)
                h << "<option value='" << subject[0] << "'>" << safe(subject[1]) << "</option>";
            h << "</select></label><button name='action' value='assignsubject'>Закрепить "
                 "предмет</button></form>";
        }
        h << "<details><summary>Изменить карточку</summary>" << beginForm(uid, "", true)
          << "<input type='hidden' name='tutor' value='" << t[0]
          << "'><label>Имя<input name='name' required maxlength='45' value='" << safe(t[1])
          << "'></label><label>Стаж, лет<input name='years' required type='number' min='0' "
             "max='80' value='"
          << t[2] << "'></label><label>О преподавателе<textarea name='about' maxlength='1000'>"
          << safe(t[3]) << "</textarea></label>" << photoField(true)
          << "<button name='action' value='edittutor'>Сохранить карточку</button></form></details>"
          << beginForm(uid) << "<input type='hidden' name='tutor' value='" << t[0]
          << "'><button class='light' name='action' value='"
          << (t[4] == "1" ? "restoretutor" : "hidetutor") << "' data-confirm='"
          << (t[4] == "1" ? "Вернуть преподавателя в каталог?"
                          : "Убрать преподавателя из каталога? Назначенные занятия сохранятся.")
          << "'>" << (t[4] == "1" ? "Вернуть преподавателя" : "Удалить из каталога")
          << "</button></form>" << beginForm(uid) << "<input type='hidden' name='tutor' value='"
          << t[0]
          << "'><button class='light' name='action' value='deletetutor' data-confirm='Удалить "
             "преподавателя окончательно? Доступ будет закрыт, история сохранится.'>Удалить "
             "окончательно</button></form></article>";
    }
    h << "</div><h2 class='history'>Кабинеты учеников</h2>";
    for (const Row& pupil :
         s.query("SELECT u.id,u.name,ifnull(c.phone,'') FROM users u LEFT JOIN credentials c ON "
                 "c.user=u.id WHERE u.role='student' ORDER BY u.id")) {
        h << "<article class='panel'><h3>" << safe(pupil[1]) << "</h3><p>Кабинет № " << pupil[0]
          << " · " << (pupil[2].empty() ? "Телефон для входа не настроен" : "+" + safe(pupil[2]))
          << "</p>";
        for (const Row& tutor : s.query("SELECT u.id,u.name FROM student_tutor_links l JOIN users "
                                        "u ON u.id=l.tutor WHERE l.student=? ORDER BY u.name",
                                        {pupil[0]}))
            h << beginForm(uid) << "<input type='hidden' name='student' value='" << pupil[0]
              << "'><input type='hidden' name='tutor' value='" << tutor[0] << "'><span>"
              << safe(tutor[1])
              << "</span><button class='light' name='action' "
                 "value='detachstudent'>Открепить</button></form>";
        h << beginForm(uid) << "<input type='hidden' name='student' value='" << pupil[0]
          << "'><label>Преподаватель<select name='tutor' required><option value=''>Выберите "
             "преподавателя</option>";
        for (const Row& tutor : s.publicTutors())
            h << "<option value='" << tutor[0] << "'>" << safe(tutor[1]) << " · " << safe(tutor[2])
              << "</option>";
        h << "</select></label><button name='action' value='attachstudent'>Прикрепить "
             "ученика</button></form></article>";
    }
    return h.str();
}

static string tutorAvailability(School& s, int user, Form& f) {
    string month = f["month"].empty() ? dateAfter(0).substr(0, 7) : f["month"];
    ostringstream h;
    h << "<p class='section-note'>Опубликуйте удобные часы на месяц или добавьте отдельное время. "
         "Одна ячейка — 30 минут для бесплатного пробного. Заявка посетителя не занимает час до "
         "подтверждения администратора.</p><div class='availability-edit'><section "
         "class='panel'><h2>Часы на месяц</h2>"
      << beginForm(to_string(user))
      << "<label>Месяц<input name='month' type='month' required value='" << safe(month) << "' min='"
      << dateAfter(0).substr(0, 7) << "' max='" << dateAfter(180).substr(0, 7)
      << "'></label><fieldset><legend>Дни недели</legend><div class='check-row'>";
    const char* days[] = {"Вс", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб"};
    for (int n = 1; n <= 7; ++n) {
        int w = n % 7;
        h << "<label><input type='checkbox' name='w" << w << "' value='1'>" << days[w]
          << "</label>";
    }
    h << "</div></fieldset><fieldset><legend>Начало занятий</legend><div class='check-row'>";
    for (int m = 480; m <= 1290; m += 30)
        h << "<label><input type='checkbox' name='m" << m << "' value='1'>"
          << (m / 60 < 10 ? "0" : "") << m / 60 << (m % 60 == 0 ? ":00" : ":30") << "</label>";
    h << "</div></fieldset><small>Будущие даты в пределах 180 дней. Шаблон добавляет часы и не "
         "удаляет ранее опубликованные.</small><button name='action' "
         "value='monthslots'>Опубликовать часы</button></form></section><section "
         "class='panel'><h2>Отдельный час</h2>"
      << beginForm(to_string(user)) << "<label>Дата<input name='day' type='date' required min='"
      << dateAfter(0) << "' max='" << dateAfter(180) << "' value='" << dateAfter(1)
      << "'></label><label>Начало<select name='hour'>";
    for (int m = 480; m <= 1290; m += 30)
        h << "<option>" << (m / 60 < 10 ? "0" : "") << m / 60 << (m % 60 == 0 ? ":00" : ":30")
          << "</option>";
    h << "</select></label><button name='action' value='addslot'>Добавить "
         "час</button></form></section></div><section class='panel'><h2>Опубликованное "
         "время</h2><form method='get' class='month-filter'><input type='hidden' name='view' "
         "value='desk'><input type='hidden' name='tab' value='availability'><input type='hidden' "
         "name='u' value='"
      << user << "'><label>Месяц<input type='month' name='month' value='" << safe(month)
      << "'></label><button class='light'>Показать</button></form><div class='slot-list'>";
    auto slots = s.query("SELECT id,day,hour FROM availability WHERE tutor=? AND substr(day,1,7)=? "
                         "ORDER BY day,hour",
                         {to_string(user), month});
    for (const Row& slot : slots) {
        h << "<div class='slot-edit-row'><span>" << when(slot[1], slot[2]) << "</span>";
        if (s.timeBusy(to_string(user), "", slot[1], slot[2], 30))
            h << "<small>Назначено занятие</small>";
        else
            h << beginForm(to_string(user), slot[0])
              << "<button name='action' value='removeslot' class='light' aria-label='Удалить "
                 "свободный час "
              << when(slot[1], slot[2]) << "'>Убрать час</button></form>";
        h << "</div>";
    }
    if (slots.empty())
        h << "<p class='empty compact'>На этот месяц часы ещё не опубликованы.</p>";
    return h.str() + "</div></section>";
}
static string formatLabel(const string& format) {
    return format == "group"      ? "Группа"
           : format == "olympiad" ? "Олимпиадная подготовка"
                                  : "Индивидуально";
}
static string selectPeople(School& s) {
    ostringstream h;
    h << "<label>Ученик<select name='student' required><option value=''>Выберите ученика</option>";
    for (const Row& r : s.query("SELECT id,name FROM users WHERE role='student' ORDER BY name"))
        h << "<option value='" << r[0] << "'>№ " << r[0] << " · " << safe(r[1]) << "</option>";
    h << "</select></label><label>Предмет<select name='subject_id' required><option "
         "value=''>Выберите предмет</option>";
    for (const Row& subject : s.publicSubjects())
        h << "<option value='" << subject[0] << "'>" << safe(subject[1]) << "</option>";
    h << "</select></label><label>Преподаватель<select name='tutor'  required><option "
         "value=''>Выберите преподавателя</option>";
    for (const Row& t : visibleTutors(s))
        h << "<option value='" << t[0] << "'>" << safe(t[1]) << " · " << safe(t[2]) << "</option>";
    h << "</select></label><label>Формат<select name='format'><option "
         "value='single'>Индивидуально</option><option value='group'>Группа "
         "(математика/физика)</option><option value='olympiad'>Олимпиадная "
         "подготовка</option></select></label>";
    return h.str();
}
static string teachingForms(School& s, int user) {
    ostringstream h;
    h << "<div class='teaching-forms'><details class='panel'><summary>Назначить занятие</summary>"
      << beginForm(to_string(user)) << selectPeople(s)
      << "<label>Название группы (только для группового занятия)<input name='group_key' "
         "maxlength='40' placeholder='Например, Физика ОГЭ · группа 1'></label><label>Дата<input "
         "name='day' type='date' required value='"
      << dateAfter(1) << "' min='" << dateAfter(-180) << "' max='" << dateAfter(180)
      << "'></label><label>Начало<select name='hour'>";
    for (int m = 480; m <= 1290; m += 30)
        h << "<option>" << (m / 60 < 10 ? "0" : "") << m / 60 << (m % 60 == 0 ? ":00" : ":30")
          << "</option>";
    h << "</select></label><label>Длительность, минут<input type='number' name='duration' "
         "value='60' min='15' max='180' step='15' required></label><small>Можно внести прошедшее "
         "занятие. Для общей группы используйте одинаковые название, начало и длительность у всех "
         "учеников.</small><button name='action' value='newlesson'>Назначить "
         "занятие</button></form></details><details class='panel'><summary>Учесть оплаченный "
         "абонемент</summary>"
      << beginForm(to_string(user)) << "<input type='hidden' name='operation_key' value='"
      << randomToken() << "'>" << selectPeople(s)
      << "<label>Количество занятий<select name='quantity'><option value='5'>5 занятий · скидка "
         "5%</option><option value='10'>10 занятий · скидка 10%</option><option value='15'>15 "
         "занятий · скидка 15%</option><option value='1'>Одно занятие · без "
         "скидки</option></select></label><label>Согласованная базовая цена за занятие, ₽<input "
         "type='number' name='base_rub' min='750' max='1000000' required placeholder='До скидки, в "
         "целых рублях'></label><small>Математика/физика — от 1500 ₽, остальные предметы — 1000 ₽, "
         "группы — от 750 ₽, олимпиадная подготовка — от 2000 ₽. Скидка рассчитывается сервером. "
         "Кнопка учитывает уже полученную оплату.</small><button name='action' "
         "value='newpackage'>Учесть оплату абонемента</button></form></details></div>";
    return h.str();
}
static string localTimestamp(const string& epoch) {
    if (epoch.empty())
        return "";
    time_t instant = static_cast<time_t>(stoll(epoch));
    tm value = *localtime(&instant);
    char out[17];
    strftime(out, sizeof out, "%d.%m.%Y %H:%M", &value);
    return out;
}
static string regularLessons(School& s, int user, const string& role) {
    string where = userRoleFromString(role) == UserRole::Admin   ? ""
                   : userRoleFromString(role) == UserRole::Tutor ? " AND l.tutor=?"
                                                                 : " AND l.student=?";
    auto rows = s.query("SELECT "
                        "l.id,u.name,t.name,l.format,l.group_key,l.day,l.hour,l.duration_minutes,l."
                        "status,ifnull(l.cancel_at,''),l.note,EXISTS(SELECT 1 FROM lesson_debits d "
                        "WHERE d.lesson=l.id),ifnull(m.name,''),s.title FROM lessons l JOIN users "
                        "u ON u.id=l.student JOIN users t ON t.id=l.tutor LEFT JOIN users m ON "
                        "m.id=l.marked_by JOIN subjects s ON s.id=l.subject_id WHERE 1=1" +
                            where +
                            " ORDER BY CASE l.status WHEN 'cancel_requested' THEN 0 WHEN "
                            "'scheduled' THEN 1 ELSE 2 END,l.day,l.hour,l.id",
                        userRoleFromString(role) == UserRole::Admin ? Row{} : Row{to_string(user)});
    ostringstream h;
    if (rows.empty())
        return "<div class='panel empty'><h3>Занятий пока нет</h3><p>Администратор добавит "
               "согласованное расписание.</p></div>";
    map<string, string> labels = {{"scheduled", "Назначено"},
                                  {"cancel_requested", "Запрошена отмена"},
                                  {"completed", "Проведено"},
                                  {"cancelled", "Отменено"}};
    for (const Row& l : rows) {
        h << "<article class='panel lesson'><div><span class='badge'>" << labels[l[8]]
          << "</span><h3>" << safe(l[13]) + " · " + formatLabel(l[3])
          << (l[4].empty() ? "" : " · " + safe(l[4])) << "</h3><p>Ученик: " << safe(l[1])
          << "</p><p>Преподаватель: " << safe(l[2]) << "</p>";
        if (!l[9].empty())
            h << "<p>Отмена зафиксирована: " << localTimestamp(l[9]) << "</p>";
        if (lessonStatusFromString(l[8]) == LessonStatus::Completed ||
            lessonStatusFromString(l[8]) == LessonStatus::Cancelled)
            h << "<p><b>" << (l[11] == "1" ? "Списано 1 занятие" : "Занятие не списано")
              << "</b> · Решение: " << safe(l[12]) << "</p><p>" << safe(l[10]) << "</p>";
        h << "</div><div><strong>" << when(l[5], l[6]) << "</strong><p>" << l[7]
          << " минут</p></div>";
        if (lessonStatusFromString(l[8]) == LessonStatus::Scheduled ||
            lessonStatusFromString(l[8]) == LessonStatus::CancelRequested) {
            if (userRoleFromString(role) == UserRole::Admin ||
                userRoleFromString(role) == UserRole::Tutor) {
                h << "<details class='lesson-mark'><summary>Отметить результат и списание</summary>"
                  << beginForm(to_string(user), l[0])
                  << "<label>Результат<select name='result' required><option "
                     "value='completed'>Проведено</option><option "
                     "value='cancelled'>Отменено</option></select></label><label>Списать "
                     "занятие?<select name='charge' required><option value=''>Выберите "
                     "решение</option><option value='yes'>Да, списать одно занятие</option><option "
                     "value='no'>Нет, не списывать</option></select></label><label>Время отмены, "
                     "если сообщено отдельно<input type='datetime-local' "
                     "name='cancel_time'></label><small>Для отмены ровно за 2 часа или раньше "
                     "списания нет. При отмене менее чем за 2 часа занятие списывается. Если время "
                     "не указано, используется время запроса ученика или текущий "
                     "момент.</small><label>Комментарий / причина исключения<textarea name='note' "
                     "maxlength='1000' placeholder='Обязательно, если решение отличается от "
                     "правила'></textarea></label><button name='action' "
                     "value='finishlesson'>Сохранить результат</button></form></details>";
            } else if (lessonStatusFromString(l[8]) == LessonStatus::Scheduled &&
                       lessonTimestamp(l[5], l[6]) > time(nullptr))
                h << beginForm(to_string(user), l[0])
                  << "<small>Менее чем за 2 часа занятие списывается. Решение фиксирует "
                     "преподаватель.</small><button class='light' name='action' "
                     "value='requestcancel' data-confirm='Передать запрос отмены "
                     "преподавателю?'>Запросить отмену</button></form>";
        }
        h << "</article>";
    }
    return h.str();
}
static string packageCards(School& s, int user, const string& role) {
    string where = userRoleFromString(role) == UserRole::Admin   ? ""
                   : userRoleFromString(role) == UserRole::Tutor ? " WHERE b.tutor=?"
                                                                 : " WHERE b.student=?";
    auto rows =
        s.query("SELECT "
                "b.id,u.name,t.name,b.format,b.quantity,b.discount,b.base_rub,b.amount_kopecks,b."
                "remaining,s.title FROM subscription_balances b JOIN users u ON u.id=b.student "
                "JOIN users t ON t.id=b.tutor JOIN subjects s ON s.id=b.subject_id" +
                    where + " ORDER BY b.id DESC",
                userRoleFromString(role) == UserRole::Admin ? Row{} : Row{to_string(user)});
    ostringstream h;
    if (rows.empty())
        return "<div class='panel empty'><h3>Абонементов пока нет</h3><p>После учёта оплаты "
               "администратором абонемент появится здесь.</p></div>";
    for (const Row& p : rows)
        h << "<article class='panel package-card'><div><h3>" << safe(p[1]) << " · " << safe(p[9])
          << " · " << formatLabel(p[3]) << "</h3><p>" << safe(p[2]) << "</p><p>" << p[4]
          << " занятий · скидка " << p[5] << "% · " << money(stoll(p[7]))
          << "</p><small>Без срока действия · № " << p[0] << "</small></div><strong>" << p[8]
          << "<small> осталось</small></strong></article>";
    return h.str();
}
static string weeklyPage(School& s, Form& f, int user) {
    string week = reportWeek(f["week"]);
    ostringstream h;
    h << "<h2 class='history'>Занятия преподавателей за неделю</h2><form method='get' "
         "class='month-filter'><input type='hidden' name='view' value='desk'><input type='hidden' "
         "name='tab' value='weekly'><input type='hidden' name='u' value='"
      << user << "'><label>Любая дата нужной недели<input type='date' name='week' value='" << week
      << "'></label><button>Показать</button></form><p class='section-note'>Неделя с "
      << when(week, "")
      << ", понедельник–воскресенье. Группа считается одним проведённым уроком преподавателя. "
         "Списания и отмены указаны по ученикам. Сумма зарплаты не рассчитывается: ставки выплат "
         "ещё не заданы.</p><div class='table-scroll'><table "
         "class='weekly-table'><thead><tr><th>Преподаватель</th><th>Проведено "
         "уроков</th><th>Учеников на проведённых</th><th>Списано занятий</th><th>Отмен со "
         "списанием</th><th>Без отметки</th></tr></thead><tbody>";
    auto rows = s.weeklyWork(week);
    for (const Row& r : rows)
        h << "<tr><td>" << safe(r[1]) << "</td><td>" << r[2] << "</td><td>" << r[3] << "</td><td>"
          << r[4] << "</td><td>" << r[5] << "</td><td>" << r[6] << "</td></tr>";
    if (rows.empty())
        h << "<tr><td colspan='6'>В этой неделе занятий пока нет.</td></tr>";
    return h.str() + "</tbody></table></div>";
}

static string workspace(School& s, int user, Form& f, const Row& profile) {
    string role = profile[0], tab = f["tab"];
    ostringstream h;
    h << "<div class='workspace-heading'><span class='eyebrow'>"
      << (userRoleFromString(role) == UserRole::Admin   ? "УПРАВЛЕНИЕ ШКОЛОЙ"
          : userRoleFromString(role) == UserRole::Tutor ? "КАБИНЕТ ПРЕПОДАВАТЕЛЯ"
                                                        : "ЛИЧНЫЙ КАБИНЕТ")
      << "</span><h1>" << safe(profile[1])
      << "</h1></div><div class='workspace'><aside class='workspace-nav'>";
    auto nav = [&](const string& key, const string& label) {
        h << "<a class='" << (tab == key ? "selected" : "") << "' href='"
          << url("desk", user, "&amp;tab=" + key) << "'>" << label << "</a>";
    };
    nav("", userRoleFromString(role) == UserRole::Admin ? "Входящие заявки" : "Моё расписание");
    if (userRoleFromString(role) == UserRole::Admin) {
        nav("subjects", "Предметы");
        nav("people", "Преподаватели и ученики");
        nav("regular", "Расписание");
        nav("trials", "Пробные занятия");
        nav("weekly", "Итоги недели");
    }
    nav("packages", "Абонементы");
    if (userRoleFromString(role) == UserRole::Tutor) {
        nav("availability", "Свободные часы");
        nav("profile", "Моя анкета");
        nav("pupils", "Мои ученики");
    }
    if (f["_demo"] == "1")
        nav("legacy", "Прежний учебный журнал");
    if (f["_demo"] == "1")
        h << "<a href='" << url("demo") << "'>Сменить учебный профиль ↗</a>";
    h << beginForm(to_string(user))
      << "<button class='light' name='action' value='logout'>Выйти</button></form></aside><section "
         "class='workspace-content'>";
    if (tab == "legacy" && f["_demo"] == "1")
        h << desk(s, to_string(user), profile);
    else if (userRoleFromString(role) == UserRole::Admin && tab == "weekly")
        h << weeklyPage(s, f, user);
    else if (tab == "packages") {
        if (userRoleFromString(role) == UserRole::Admin)
            h << teachingForms(s, user);
        h << "<h2 class='history'>Абонементы</h2>" << packageCards(s, user, role);
    } else if (userRoleFromString(role) == UserRole::Admin && tab == "regular")
        h << teachingForms(s, user) << "<h2 class='history'>Расписание</h2>"
          << regularLessons(s, user, role);
    else if (userRoleFromString(role) == UserRole::Admin && tab == "subjects")
        h << adminSubjects(s, user);
    else if (userRoleFromString(role) == UserRole::Admin && tab == "people")
        h << adminPeople(s, user);
    else if (userRoleFromString(role) == UserRole::Admin && tab == "trials")
        h << "<h2 class='history'>Пробные занятия</h2>" << trialCards(s, user, role);
    else if (userRoleFromString(role) == UserRole::Admin)
        h << "<h2 class='history'>Входящие заявки</h2>" << adminLeads(s, user);
    else if (userRoleFromString(role) == UserRole::Tutor && tab == "pupils") {
        h << "<section class='panel'><h2>Мои ученики</h2>";
        auto pupils = s.query("SELECT u.name FROM student_tutor_links l JOIN users u ON "
                              "u.id=l.student WHERE l.tutor=? ORDER BY u.name",
                              {to_string(user)});
        if (pupils.empty())
            h << "<p>Ученики пока не прикреплены.</p>";
        for (const Row& pupil : pupils)
            h << "<p>" << safe(pupil[0]) << "</p>";
        h << "</section>";
    } else if (userRoleFromString(role) == UserRole::Tutor && tab == "profile") {
        Row info = s.one("SELECT u.name,t.years,t.about FROM users u JOIN tutor_subjects t ON "
                         "t.tutor=u.id WHERE u.id=?",
                         {to_string(user)});
        h << "<section class='panel'><h2>Моя анкета</h2>";
        if (!s.query("SELECT tutor FROM tutor_visibility WHERE tutor=? AND hidden=1",
                     {to_string(user)})
                 .empty())
            h << "<p>Анкета пока не опубликована. Обратитесь к администратору для публикации.</p>";
        h << beginForm(to_string(user), "", true)
          << "<label>Имя<input name='name' required maxlength='60' value='" << safe(info[0])
          << "'></label><label>Стаж<input type='number' name='years' min='0' max='80' required "
             "value='"
          << safe(info[1]) << "'></label><label>О себе<textarea name='about' maxlength='1000'>"
          << safe(info[2])
          << "</textarea></label><label>Фотография<input type='file' name='photo' "
             "accept='image/png,image/jpeg'></label><button name='action' "
             "value='editownprofile'>Сохранить анкету</button></form></section>";
    } else if (userRoleFromString(role) == UserRole::Tutor && tab == "availability")
        h << tutorAvailability(s, user, f);
    else
        h << "<h2 class='history'>Мои занятия</h2>" << regularLessons(s, user, role)
          << "<h2 class='history'>Пробные занятия</h2>" << trialCards(s, user, role);
    return h.str() + "</section></div>";
}
string page(School& s, int user, Form f) {
    renderCsrf = f["_csrf"];
    Row profile = user == 0 ? Row{"guest", "Посетитель", ""}
                            : s.one("SELECT role,name,ifnull(grade,'') FROM users WHERE id=?",
                                    {to_string(user)});
    string view = f["view"];
    ostringstream h;
    h << top() << "<header class='site-header'><div class='wrap bar'><a class='brand' href='"
      << url("home", user)
      << "'><img class='brand-symbol' src='/web/logo.svg' width='38' height='38' alt=''><span "
         "class='brand-word'>online<span>Tutor</span></span></a><nav aria-label='Основное меню'><a "
         "href='"
      << url("home", user) << "'>О нас</a>" << headerTutorsMenu(s, user) << "<a href='"
      << url("exams", user)
      << "'>ЕГЭ и ОГЭ</a></nav><div class='header-actions'><details "
         "class='header-contacts'><summary aria-label='Контакты школы'><svg width='23' height='23' "
         "viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.8' "
         "aria-hidden='true'><path d='M5 3h4l2 5-3 2c1 3 3 5 6 6l2-3 5 2v4c0 2-2 3-4 2C9 19 5 15 3 "
         "7c-1-2 0-4 2-4Z'/></svg></summary>"
      << directContacts() << "</details><a class='tutor-join-link' href='"
      << url("tutor-register", user) << "'>Стать репетитором</a><a class='login-link' href='"
      << url(user == 0 ? "login" : "desk", user) << "'>"
      << (user == 0 ? "Войти ↗" : safe(profile[1]))
      << "</a></div></div></header><main class='wrap'>";
    if (f["_demo"] == "1")
        h << "<p class='demo-banner'>Включён режим защиты: доступно учебное переключение профилей "
             "без пароля.</p>";
    if (f["ok"] == "1" && view != "thanks")
        h << "<p class='success' role='status'>Изменения сохранены</p>";
    if (view == "desk" && user != 0)
        h << workspace(s, user, f, profile);
    else if (view == "demo" && f["_demo"] == "1")
        h << demoProfiles(s);
    else if (view == "login" || view == "register" || view == "desk")
        h << authPage(user, f);
    else if (view == "tutor-register")
        h << tutorRegistrationPage(s, user, f);
    else if (view == "tutors")
        h << publicCatalog(s, user, f);
    else if (view == "tutor")
        h << tutorDetails(s, user, f);
    else if (view == "exams")
        h << examsPage(user);
    else if (view == "subjects")
        h << subjectsPage(s, user);
    else if (view == "formats")
        h << formatsPage(user);
    else if (view == "apply")
        h << applyPage(s, user, f);
    else if (view == "thanks")
        h << "<section class='thanks panel'><span class='thank-flower'>✳</span><span "
             "class='eyebrow'>ЗАЯВКА "
             "ПОЛУЧЕНА</span><h1>Давайте<br><em>познакомимся!</em></h1><p>Администратор свяжется с "
             "вами по указанному номеру. Если вы выбрали час, он будет согласован перед "
             "подтверждением.</p><a class='link' href='"
          << url("home", user) << "'>На главную ↗</a></section>";
    else
        h << publicHome(s, user);
    h << "</main><footer class='site-footer'><div class='wrap footer-main'><a class='brand' href='"
      << url("home", user) << "'>onlineTutor<span>Лёгкий путь к знаниям.</span></a><div><a href='"
      << url("subjects", user) << "'>Предметы</a><a href='" << url("tutors", user)
      << "'>Преподаватели</a><button type='button' class='footer-contact-link' data-open-contacts "
         "aria-haspopup='dialog' aria-controls='contacts-dialog'>Связаться с "
         "администратором</button></div></div><p class='wrap demo-note'>Локальная учебная версия. "
         "Демонстрационные преподаватели вымышлены. Используйте вымышленные данные при "
         "проверке.</p></footer>"
      << contactsDialog() << "</body></html>";
    return h.str();
}
string errorPage(int user, const string& message) {
    return top() +
           "<main class='wrap'><article class='panel empty'><h1>Не получилось<br>выполнить "
           "действие</h1><p>" +
           safe(message) +
           "</p><p>Вернитесь назад в браузере, проверьте данные и повторите.</p><a class='link' "
           "href='" +
           url(user == 0 ? "home" : "desk", user) +
           "'>Продолжить</a></article></main></body></html>";
}
