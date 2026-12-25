#pragma once

#include <string_view>

// Stored values remain text in SQLite for compatibility with existing databases.
enum class LeadStatus { New, Contacted, Confirmed, Rejected, Unknown };

inline LeadStatus leadStatusFromString(std::string_view value) {
    if (value == "new")
        return LeadStatus::New;
    if (value == "contacted")
        return LeadStatus::Contacted;
    if (value == "confirmed")
        return LeadStatus::Confirmed;
    if (value == "rejected")
        return LeadStatus::Rejected;
    return LeadStatus::Unknown;
}

inline std::string_view leadStatusToString(LeadStatus status) {
    switch (status) {
    case LeadStatus::New:
        return "new";
    case LeadStatus::Contacted:
        return "contacted";
    case LeadStatus::Confirmed:
        return "confirmed";
    case LeadStatus::Rejected:
        return "rejected";
    case LeadStatus::Unknown:
        return "";
    }
    return "";
}
