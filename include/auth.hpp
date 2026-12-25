#pragma once
#include "school.hpp"
#include <ctime>

std::string randomToken();
bool secureEqual(const std::string& left, const std::string& right);
std::string normalizedPhone(const std::string& input);

// PBKDF2 and randomness are supplied by Windows CNG / macOS system libraries.
// This class handles account/session storage; it never trusts an HTTP user id.
class Auth {
    School& school;
    std::map<std::string, std::pair<int, std::time_t>> failures;
    std::string newSession(int user);

  public:
    explicit Auth(School& value) : school(value) {}
    std::string registerAccount(const Form& form);
    std::string login(const std::string& phone, const std::string& password);
    int userForSession(const std::string& token);
    void logout(const std::string& token);
    void createLogin(int user, const std::string& phone, const std::string& password);
};
