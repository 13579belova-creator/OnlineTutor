#pragma once
#include "school.hpp"

std::string page(School& school, int user, Form form);
std::string errorPage(int user, const std::string& message);
