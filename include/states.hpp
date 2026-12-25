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

enum class UserRole { Guest, Student, Tutor, Admin, Unknown };
inline UserRole userRoleFromString(std::string_view value) {
    if (value == "guest")
        return UserRole::Guest;
    if (value == "student")
        return UserRole::Student;
    if (value == "tutor")
        return UserRole::Tutor;
    if (value == "admin")
        return UserRole::Admin;
    return UserRole::Unknown;
}

enum class LessonStatus { Scheduled, CancelRequested, Completed, Cancelled, Unknown };
inline LessonStatus lessonStatusFromString(std::string_view value) {
    if (value == "scheduled")
        return LessonStatus::Scheduled;
    if (value == "cancel_requested")
        return LessonStatus::CancelRequested;
    if (value == "completed")
        return LessonStatus::Completed;
    if (value == "cancelled")
        return LessonStatus::Cancelled;
    return LessonStatus::Unknown;
}
inline std::string_view lessonStatusToString(LessonStatus value) {
    switch (value) {
    case LessonStatus::Scheduled:
        return "scheduled";
    case LessonStatus::CancelRequested:
        return "cancel_requested";
    case LessonStatus::Completed:
        return "completed";
    case LessonStatus::Cancelled:
        return "cancelled";
    case LessonStatus::Unknown:
        return "";
    }
    return "";
}

enum class ApplicationStatus { Waiting, Confirmed, Cancelled, Visited, Missed, Unknown };
inline ApplicationStatus applicationStatusFromString(std::string_view value) {
    if (value == "waiting")
        return ApplicationStatus::Waiting;
    if (value == "confirmed")
        return ApplicationStatus::Confirmed;
    if (value == "cancelled")
        return ApplicationStatus::Cancelled;
    if (value == "visited")
        return ApplicationStatus::Visited;
    if (value == "missed")
        return ApplicationStatus::Missed;
    return ApplicationStatus::Unknown;
}
