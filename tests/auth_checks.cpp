#include "auth.hpp"
#include <iostream>
#include <stdexcept>
using namespace std;

static void check(bool result, const string& name) {
    if (!result)
        throw runtime_error("FAIL: " + name);
    cout << "OK  " << name << endl;
}
int runAuthTests() {
    School s(":memory:");
    Auth auth(s);
    const string password = "A classroom passphrase 2026!";
    Form signup = {{"name", "Тестовый пользователь"},
                   {"phone", "8 (900) 000-00-31"},
                   {"password", password},
                   {"password_again", password},
                   {"role", "admin"},
                   {"u", "200"}};
    string session = auth.registerAccount(signup);
    int id = auth.userForSession(session);
    check(id > 200 && s.one("SELECT role FROM users WHERE id=?", {to_string(id)})[0] == "student",
          "Регистрация создаёт собственный кабинет и не принимает роль администратора из формы");
    auto stored = s.one("SELECT phone,salt,password_hash,iterations FROM credentials WHERE user=?",
                        {to_string(id)});
    check(stored[0] == "79000000031" && stored[1].size() == 64 && stored[2].size() == 64 &&
              stored[2] != password && stored[3] == "600000",
          "Телефон нормализован, пароль хранится как библиотечный PBKDF2 с солью");
    check(s.one("SELECT token_hash FROM sessions")[0] != session,
          "Открытый токен сеанса не хранится в БД");
    auth.logout(session);
    check(auth.userForSession(session) == 0, "Выход отзывает сеанс на сервере");
    string next = auth.login("+7 900 000 00 31", password);
    check(auth.userForSession(next) == id && next != session,
          "Вход по телефону и паролю выдаёт новый сеанс");
    s.query("UPDATE sessions SET expires=0");
    check(auth.userForSession(next) == 0, "Просроченный сеанс не открывает кабинет");
    check(auth.userForSession("not-a-token") == 0, "Неверный формат токена безопасно отклоняется");
    bool duplicate = false;
    try {
        auth.registerAccount(signup);
    } catch (const Problem& p) {
        duplicate = p.code == 409;
    }
    check(duplicate && s.one("SELECT count(*) FROM credentials")[0] == "1",
          "Повторная регистрация того же телефона не создаёт лишний аккаунт");
    Form weak = signup;
    weak["phone"] = "79000000032";
    weak["password"] = "123";
    weak["password_again"] = "123";
    bool refused = false;
    try {
        auth.registerAccount(weak);
    } catch (const Problem& p) {
        refused = p.code == 400;
    }
    check(refused, "Слишком короткий пароль отклонён до сохранения");
    Form four = signup;
    four["phone"] = "79000000032";
    four["password"] = "1234";
    four["password_again"] = "1234";
    string shortSession = auth.registerAccount(four);
    int shortUser = auth.userForSession(shortSession);
    check(shortUser > 200 && auth.userForSession(auth.login("79000000032", "1234")) == shortUser,
          "Пароль ровно из четырёх символов принимается при регистрации и входе");
    Form second = signup;
    second["phone"] = "79000000033";
    second["password_again"] = "Different passphrase 2026!";
    refused = false;
    try {
        auth.registerAccount(second);
    } catch (const Problem& p) {
        refused = p.code == 400;
    }
    check(refused, "Несовпадающие пароли не создают аккаунт");
    auth.createLogin(200, "79000000034", "1234");
    check(auth.userForSession(auth.login("79000000034", "1234")) == 200,
          "Служебное создание входа сохраняет существующую роль администратора");
    int failures = 0;
    for (int n = 0; n < 5; ++n) {
        try {
            auth.login("79000000031", "Incorrect passphrase");
        } catch (const Problem& p) {
            if (p.code == 401)
                ++failures;
        }
    }
    refused = false;
    try {
        auth.login("79000000031", password);
    } catch (const Problem& p) {
        refused = p.code == 429;
    }
    check(failures == 5 && refused,
          "После пяти неверных попыток включается временное ограничение входа");
    cout << "Проверки аккаунтов пройдены." << endl;
    return 0;
}
