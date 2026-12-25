#include "auth.hpp"
#include <array>
#include <cstdlib>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#elif defined(__APPLE__)
#include <CommonCrypto/CommonKeyDerivation.h>
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonCryptoError.h>
#elif defined(__linux__)
#include <openssl/evp.h>
#include <openssl/rand.h>
#else
#error Unsupported cryptography platform
#endif
using namespace std;

namespace {
constexpr int iterations = 600000;
string hex(const unsigned char* data, size_t size) {
    static const char digits[] = "0123456789abcdef";
    string out;
    out.reserve(size * 2);
    for (size_t i = 0; i < size; ++i) {
        out += digits[data[i] >> 4];
        out += digits[data[i] & 15];
    }
    return out;
}
string bytes(const string& value) {
    if (value.size() % 2)
        throw runtime_error("Invalid stored credential");
    string out;
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        throw runtime_error("Invalid stored credential");
    };
    for (size_t i = 0; i < value.size(); i += 2)
        out += char(digit(value[i]) * 16 + digit(value[i + 1]));
    return out;
}
bool validToken(const string& value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == string::npos;
}
string sha256(const string& value) {
    array<unsigned char, 32> out{};
#ifdef _WIN32
    BCRYPT_ALG_HANDLE provider = nullptr;
    if (BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        throw runtime_error("Hash provider unavailable");
    NTSTATUS result =
        BCryptHash(provider, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(value.data())),
                   static_cast<ULONG>(value.size()), out.data(), static_cast<ULONG>(out.size()));
    BCryptCloseAlgorithmProvider(provider, 0);
    if (result < 0)
        throw runtime_error("Hash operation failed");
#elif defined(__APPLE__)
    CC_SHA256(value.data(), static_cast<CC_LONG>(value.size()), out.data());
#else
    unsigned int length = 0;
    if (EVP_Digest(value.data(), value.size(), out.data(), &length, EVP_sha256(), nullptr) != 1 ||
        length != out.size())
        throw runtime_error("Hash operation failed");
#endif
    return hex(out.data(), out.size());
}
string passwordHash(const string& password, const string& salt, int rounds = iterations) {
    if (rounds < iterations || rounds > 2000000)
        throw runtime_error("Invalid stored credential settings");
    string rawSalt = bytes(salt);
    array<unsigned char, 32> out{};
#ifdef _WIN32
    BCRYPT_ALG_HANDLE provider = nullptr;
    if (BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr,
                                    BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
        throw runtime_error("Password provider unavailable");
    NTSTATUS result = BCryptDeriveKeyPBKDF2(
        provider, reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
        static_cast<ULONG>(password.size()), reinterpret_cast<PUCHAR>(rawSalt.data()),
        static_cast<ULONG>(rawSalt.size()), rounds, out.data(), static_cast<ULONG>(out.size()), 0);
    BCryptCloseAlgorithmProvider(provider, 0);
    if (result < 0)
        throw runtime_error("Password operation failed");
#elif defined(__APPLE__)
    if (CCKeyDerivationPBKDF(kCCPBKDF2, password.data(), password.size(),
                             reinterpret_cast<const unsigned char*>(rawSalt.data()), rawSalt.size(),
                             kCCPRFHmacAlgSHA256, rounds, out.data(), out.size()) != kCCSuccess)
        throw runtime_error("Password operation failed");
#else
    if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
                          reinterpret_cast<const unsigned char*>(rawSalt.data()),
                          static_cast<int>(rawSalt.size()), rounds, EVP_sha256(),
                          static_cast<int>(out.size()), out.data()) != 1)
        throw runtime_error("Password operation failed");
#endif
    return hex(out.data(), out.size());
}
void checkedPassword(const string& password) {
    size_t chars = 0;
    for (unsigned char c : password)
        if ((c & 0xc0) != 0x80)
            ++chars;
    if (chars < 4 || chars > 128 || password.size() > 512 || password.find('\0') != string::npos)
        throw Problem{
            400,
            "Пароль должен содержать от 4 до 128 символов. Можно использовать фразу с пробелами."};
}
string field(const Form& form, const string& name) {
    auto p = form.find(name);
    return p == form.end() ? "" : p->second;
}
} // namespace

string randomToken() {
    array<unsigned char, 32> raw{};
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, raw.data(), static_cast<ULONG>(raw.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        throw runtime_error("Random provider unavailable");
#elif defined(__APPLE__)
    arc4random_buf(raw.data(), raw.size());
#else
    if (RAND_bytes(raw.data(), static_cast<int>(raw.size())) != 1)
        throw runtime_error("Random provider unavailable");
#endif
    return hex(raw.data(), raw.size());
}
bool secureEqual(const string& left, const string& right) {
    if (left.size() != right.size())
        return false;
    volatile unsigned char difference = 0;
    for (size_t i = 0; i < left.size(); ++i)
        difference =
            static_cast<unsigned char>(difference | (static_cast<unsigned char>(left[i]) ^
                                                     static_cast<unsigned char>(right[i])));
    return difference == 0;
}
string normalizedPhone(const string& raw) {
    string out;
    if (raw.size() > 40)
        throw Problem{400, "Проверьте номер телефона."};
    for (char c : raw) {
        if (c >= '0' && c <= '9')
            out += c;
        else if (string("+ ()-").find(c) == string::npos)
            throw Problem{400, "Проверьте номер телефона."};
    }
    if (out.size() < 10 || out.size() > 15)
        throw Problem{400, "В телефоне должно быть от 10 до 15 цифр."};
    if (out.size() == 11 && out[0] == '8')
        out[0] = '7';
    return out;
}
string Auth::newSession(int user) {
    string token = randomToken();
    school.query("DELETE FROM sessions WHERE expires<=cast(strftime('%s','now') AS INTEGER)");
    school.query("INSERT INTO sessions(token_hash,user,expires) "
                 "VALUES(?,?,cast(strftime('%s','now') AS INTEGER)+28800)",
                 {sha256(token), to_string(user)});
    return token;
}
string Auth::registerAccount(const Form& form) {
    string phone = normalizedPhone(field(form, "phone")), name = field(form, "name"),
           password = field(form, "password");
    if (name.find_first_not_of(" \t\r\n") == string::npos || name.size() > 240 ||
        name.find('\0') != string::npos)
        throw Problem{400, "Укажите ваше имя."};
    checkedPassword(password);
    if (!secureEqual(password, field(form, "password_again")))
        throw Problem{400, "Пароли не совпадают."};
    string salt = randomToken(), hash = passwordHash(password, salt);
    school.query("BEGIN IMMEDIATE");
    try {
        if (!school.query("SELECT user FROM credentials WHERE phone=?", {phone}).empty())
            throw Problem{
                409,
                "Не удалось создать аккаунт. Проверьте данные или войдите в существующий кабинет."};
        bool tutor = field(form, "action") == "registertutor";
        string subject, about, years;
        if (tutor) {
            subject = to_string(integer(field(form, "subject_id")));
            int experience = integer(field(form, "years"));
            about = field(form, "about");
            if (experience < 0 || experience > 80 || about.size() > 4000)
                throw Problem{400, "Проверьте стаж и описание."};
            years = to_string(experience);
            school.one("SELECT id FROM subjects WHERE id=? AND NOT EXISTS(SELECT 1 FROM "
                       "subject_visibility WHERE subject=? AND hidden=1)",
                       {subject, subject});
        }
        school.query("INSERT INTO users(role,name) VALUES(?,?)",
                     {tutor ? "tutor" : "student", name});
        int user = integer(school.one("SELECT last_insert_rowid()")[0]);
        if (tutor) {
            string uid = to_string(user);
            school.query("INSERT INTO tutor_subjects(tutor,subject,years,about) VALUES(?,?,?,?)",
                         {uid, subject, years, about});
            school.query("INSERT INTO tutor_subject_links(tutor,subject) VALUES(?,?)",
                         {uid, subject});
            school.query("INSERT INTO tutor_visibility(tutor,hidden) VALUES(?,1)", {uid});
        }
        school.query(
            "INSERT INTO credentials(user,phone,salt,password_hash,iterations) VALUES(?,?,?,?,?)",
            {to_string(user), phone, salt, hash, to_string(iterations)});
        string token = newSession(user);
        school.query("COMMIT");
        return token;
    } catch (...) {
        school.query("ROLLBACK");
        throw;
    }
}
string Auth::login(const string& rawPhone, const string& password) {
    string phone = normalizedPhone(rawPhone);
    if (password.size() > 512)
        throw Problem{400, "Слишком длинный пароль."};
    auto now = time(nullptr);
    for (auto it = failures.begin(); it != failures.end();) {
        if (it->second.second + 300 < now)
            it = failures.erase(it);
        else
            ++it;
    }
    auto found = failures.find(phone);
    if (found != failures.end() && found->second.first >= 5 && found->second.second + 60 > now)
        throw Problem{429, "Слишком много попыток. Попробуйте через минуту."};
    auto rows = school.query(
        "SELECT user,salt,password_hash,iterations FROM credentials WHERE phone=?", {phone});
    string hash = passwordHash(password, rows.empty() ? string(64, '0') : rows[0][1],
                               rows.empty() ? iterations : integer(rows[0][3]));
    if (rows.empty() || !secureEqual(hash, rows[0][2])) {
        auto& attempt = failures[phone];
        ++attempt.first;
        attempt.second = now;
        throw Problem{401, "Неверный телефон или пароль."};
    }
    failures.erase(phone);
    return newSession(integer(rows[0][0]));
}
int Auth::userForSession(const string& token) {
    if (!validToken(token))
        return 0;
    auto rows = school.query("SELECT user FROM sessions WHERE token_hash=? AND "
                             "expires>cast(strftime('%s','now') AS INTEGER)",
                             {sha256(token)});
    return rows.empty() ? 0 : integer(rows[0][0]);
}
void Auth::logout(const string& token) {
    if (validToken(token))
        school.query("DELETE FROM sessions WHERE token_hash=?", {sha256(token)});
}
void Auth::createLogin(int user, const string& rawPhone, const string& password) {
    string phone = normalizedPhone(rawPhone);
    checkedPassword(password);
    school.one("SELECT id FROM users WHERE id=?", {to_string(user)});
    if (!school
             .query("SELECT user FROM credentials WHERE user=? OR phone=?",
                    {to_string(user), phone})
             .empty())
        throw Problem{409, "Для этого профиля или телефона вход уже настроен."};
    string salt = randomToken();
    school.query(
        "INSERT INTO credentials(user,phone,salt,password_hash,iterations) VALUES(?,?,?,?,?)",
        {to_string(user), phone, salt, passwordHash(password, salt), to_string(iterations)});
}
