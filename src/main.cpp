#include "httplib.h"
#include "pages.hpp"
#include <memory>
#include "auth.hpp"
#include <iostream>
#include <mutex>
#include <cstdlib>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <termios.h>
#include <unistd.h>
#endif
using namespace std;

static string cookieValue(const httplib::Request& req, const string& name) {
    string cookies = req.get_header_value("Cookie");
    istringstream input(cookies);
    string part;
    while (getline(input, part, ';')) {
        auto first = part.find_first_not_of(' ');
        if (first == string::npos)
            continue;
        part = part.substr(first);
        if (part.rfind(name + "=", 0) == 0)
            return part.substr(name.size() + 1);
    }
    return "";
}
static bool tokenShape(const string& value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == string::npos;
}
static void setCookie(httplib::Response& response, const string& name, const string& value,
                      int age) {
    // Bound to loopback HTTP for the classroom. Add Secure when deployed behind HTTPS.
    response.set_header("Set-Cookie",
                        name + "=" + value +
                            "; Path=/; HttpOnly; SameSite=Strict; Max-Age=" + to_string(age));
}
static string readPassword() {
#ifdef _WIN32
    HANDLE handle = GetStdHandle(STD_INPUT_HANDLE);
    DWORD original = 0;
    if (!GetConsoleMode(handle, &original))
        throw runtime_error("Open a console to configure credentials");
    SetConsoleMode(handle, original & ~ENABLE_ECHO_INPUT);
    string value;
    getline(cin, value);
    SetConsoleMode(handle, original);
#else
    termios original{};
    if (tcgetattr(STDIN_FILENO, &original) != 0)
        throw runtime_error("Open a terminal to configure credentials");
    termios hidden = original;
    hidden.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &hidden);
    string value;
    getline(cin, value);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &original);
#endif
    cout << endl;
    return value;
}
int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        if (argc > 1 && string(argv[1]) == "--test")
            return runTests();
        School school("school.db");
        Auth auth(school);
        if (argc == 3 && string(argv[1]) == "--create-login") {
            int user = integer(argv[2]);
            school.one("SELECT id FROM users WHERE id=?", {to_string(user)});
            string phone;
            cout << "Телефон для входа: ";
            getline(cin, phone);
            cout << "Пароль (4–128 символов, ввод скрыт): ";
            string password = readPassword();
            auth.createLogin(user, phone, password);
            cout << "Вход настроен. Пароль не записан в журнал." << endl;
            return 0;
        }
        const char* setting = getenv("ONLINETUTOR_DEMO");
        bool demo = setting && string(setting) == "1";
        unique_ptr<httplib::Server> instance;
        mutex gate;
        int port = 8080;
        // Each local copy needs its own port. The library default enables
        // SO_REUSEPORT on macOS, which can mix requests between two copies.
        auto socketOptions = [](socket_t socket) {
            int option = 1;
#ifdef _WIN32
            setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                       reinterpret_cast<const char*>(&option), sizeof(option));
#else
            setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));
#endif
        };
        for (; port < 8090; ++port) {
            // A failed bind decommissions this library's Server instance.
            instance = make_unique<httplib::Server>();
            instance->set_socket_options(socketOptions);
            if (instance->bind_to_port("127.0.0.1", port))
                break;
        }
        if (port == 8090)
            throw runtime_error("Cannot bind loopback ports 8080-8089");
        auto& server = *instance;
        map<string, pair<int, time_t>> requestCounts;
        server.set_payload_max_length(2 * 1024 * 1024 + 64 * 1024);
        if (!server.set_mount_point("/web", "web"))
            throw runtime_error("Folder web is missing");
        auto handle = [&](const httplib::Request& req, httplib::Response& res) {
            lock_guard<mutex> lock(gate);
            int user = 0;
            string csrf = cookieValue(req, "ot_csrf");
            if (!tokenShape(csrf)) {
                csrf = randomToken();
                setCookie(res, "ot_csrf", csrf, 3600);
            }
            string session = cookieValue(req, "ot_session");
            res.set_header("Cache-Control", "no-store");
            res.set_header("X-Content-Type-Options", "nosniff");
            res.set_header("X-Frame-Options", "DENY");
            res.set_header("Referrer-Policy", "same-origin");
            res.set_header(
                "Content-Security-Policy",
                "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src "
                "'self' data:; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
            Form form(req.params.begin(), req.params.end());
            form.erase("_error");
            form.erase("_photo_bytes");
            try {
                if (req.is_multipart_form_data()) {
                    if (req.files.size() > 32)
                        throw Problem{400, "Слишком много полей формы."};
                    bool photoSeen = false;
                    for (const auto& entry : req.files) {
                        const auto& part = entry.second;
                        if (entry.first == "photo") {
                            if (photoSeen)
                                throw Problem{400, "Выберите одну фотографию."};
                            photoSeen = true;
                            if (!part.filename.empty())
                                form["_photo_bytes"] = part.content;
                        } else {
                            if (entry.first == "_photo_bytes" || !part.filename.empty() ||
                                part.content.size() > 16384 || form.count(entry.first))
                                throw Problem{400, "Проверьте поля формы."};
                            form[entry.first] = part.content;
                        }
                    }
                    form.erase("_error");
                } else if (req.body.size() > 16384)
                    throw Problem{413, "Форма слишком большая."};
                string host = req.get_header_value("Host");
                if (host != "127.0.0.1:" + to_string(port) &&
                    host != "localhost:" + to_string(port))
                    throw Problem{400, "Откройте адрес из консоли приложения."};
                user = auth.userForSession(session);
                if (demo && form.count("u"))
                    user = integer(form["u"]);
                if (req.method == "POST") {
                    string origin = req.get_header_value("Origin");
                    if (req.get_header_value("Sec-Fetch-Site") == "cross-site" ||
                        (!origin.empty() && origin != "http://" + host))
                        throw Problem{403, "Отправьте форму со страницы школы."};
                    if (!tokenShape(form["_csrf"]) || !secureEqual(form["_csrf"], csrf))
                        throw Problem{403, "Форма устарела. Обновите страницу и повторите."};
                    auto now = time(nullptr);
                    for (auto it = requestCounts.begin(); it != requestCounts.end();) {
                        if (it->second.second + 60 <= now)
                            it = requestCounts.erase(it);
                        else
                            ++it;
                    }
                    auto& count = requestCounts[req.remote_addr];
                    if (count.second == 0)
                        count.second = now;
                    if (++count.first > 60)
                        throw Problem{429, "Слишком много запросов. Попробуйте через минуту."};
                    string action = form["action"];
                    if (action == "register" || action == "registertutor" || action == "login") {
                        string token = action != "login"
                                           ? auth.registerAccount(form)
                                           : auth.login(form["phone"], form["password"]);
                        auth.logout(session);
                        setCookie(res, "ot_session", token, 28800);
                        setCookie(res, "ot_csrf", randomToken(), 3600);
                        res.set_redirect("/?view=desk", 303);
                        return;
                    }
                    if (action == "logout") {
                        auth.logout(session);
                        setCookie(res, "ot_session", "", 0);
                        setCookie(res, "ot_csrf", randomToken(), 3600);
                        res.set_redirect("/", 303);
                        return;
                    }
                    school.act(user, form);
                    string view = action == "inquire" ? "thanks" : "desk", tab;
                    if (action == "deletetutor" || action == "hidetutor" ||
                        action == "restoretutor" || action == "newtutor" || action == "edittutor" ||
                        action == "assignsubject" || action == "unassignsubject")
                        tab = "people";
                    if (action == "deletesubject" || action == "newsubject" ||
                        action == "renamesubject" || action == "hidesubject" ||
                        action == "restoresubject" ||
                        ((action == "assignsubject" || action == "unassignsubject") &&
                         form["catalog_from"] == "subjects"))
                        tab = "subjects";
                    if (action == "addslot" || action == "monthslots" || action == "removeslot")
                        tab = "availability";
                    if (action == "attachstudent" || action == "detachstudent")
                        tab = "people";
                    if (action == "editownprofile")
                        tab = "profile";
                    if (action == "newpackage")
                        tab = "packages";
                    if (action == "newlesson")
                        tab = "regular";
                    res.set_redirect("/?view=" + view + "&tab=" + tab + "&ok=1" +
                                         (demo ? "&u=" + to_string(user) : ""),
                                     303);
                } else {
                    form["_csrf"] = csrf;
                    form["_demo"] = demo ? "1" : "0";
                    res.set_content(page(school, user, form), "text/html; charset=utf-8");
                }
            } catch (const Problem& problem) {
                res.status = problem.code;
                if (form["action"] == "register" || form["action"] == "registertutor" ||
                    form["action"] == "login") {
                    Form error = {{"view", form["action"] == "registertutor" ? "tutor-register"
                                           : form["action"] == "register"    ? "register"
                                                                             : "login"},
                                  {"_error", problem.message},
                                  {"_csrf", csrf},
                                  {"_demo", demo ? "1" : "0"}};
                    res.set_content(page(school, 0, error), "text/html; charset=utf-8");
                } else
                    res.set_content(errorPage(user, problem.message), "text/html; charset=utf-8");
            } catch (const exception&) {
                cerr << "Request failed: internal error" << endl;
                res.status = 500;
                res.set_content(errorPage(user, "Не удалось выполнить операцию. Попробуйте позже."),
                                "text/html; charset=utf-8");
            }
        };
        server.Get("/", handle);
        server.Post("/action", handle);
        string address = "http://127.0.0.1:" + to_string(port) + "/";
        cout << "onlineTutor: "
             << (demo ? "учебное переключение профилей" : "вход по телефону и паролю") << endl
             << address << endl;
#ifdef _WIN32
        if (!(argc > 1 && string(argv[1]) == "--no-browser"))
            ShellExecuteA(nullptr, "open", address.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
        return server.listen_after_bind() ? 0 : 1;
    } catch (const Problem& p) {
        cerr << p.message << endl;
        return 1;
    } catch (const exception& e) {
        cerr << e.what() << endl;
        return 1;
    }
}
