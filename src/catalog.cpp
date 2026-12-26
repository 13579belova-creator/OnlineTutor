#include "school.hpp"
#include "orm.hpp"
using namespace std;

namespace {
string cleanTitle(const string& raw) {
    string out;
    bool gap = false;
    for (unsigned char c : raw) {
        if (c == 0 || (c < 32 && c != '\t' && c != '\r' && c != '\n'))
            throw Problem{400, "Проверьте название предмета."};
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!out.empty())
                gap = true;
            continue;
        }
        if (gap)
            out += ' ';
        out += static_cast<char>(c);
        gap = false;
    }
    if (out.empty() || out.size() > 240)
        throw Problem{400, "Укажите название предмета длиной до 60 букв."};
    return out;
}
// School titles use Russian and Latin letters. Avoid treating ASCII-only SQLite
// NOCASE as a Unicode comparison; keep display spelling and compare a separate key.
string titleKey(string value) {
    string out;
    for (size_t i = 0; i < value.size(); ++i) {
        unsigned char c = value[i];
        if (c >= 'A' && c <= 'Z')
            out += char(c + 32);
        else if (c == 0xd0 && i + 1 < value.size()) {
            unsigned char next = value[i + 1];
            if (next == 0x81) {
                out += char(0xd1);
                out += char(0x91);
                ++i;
            } else if (next >= 0x90 && next <= 0x9f) {
                out += char(0xd0);
                out += char(next + 32);
                ++i;
            } else if (next >= 0xa0 && next <= 0xaf) {
                out += char(0xd1);
                out += char(next - 32);
                ++i;
            } else
                out += value[i];
        } else
            out += value[i];
    }
    return out;
}
} // namespace

Rows School::publicSubjects(const string& tutor) {
    return read(ReadModel::PublicSubjects, {tutor, tutor});
}
string School::teachingSubject(const string& tutor, const string& requested) {
    auto active = publicSubjects(tutor);
    if (!requested.empty()) {
        string id = to_string(integer(requested));
        for (const Row& subject : active)
            if (subject[0] == id)
                return id;
        throw Problem{404, "Этот предмет не закреплён за преподавателем или удалён из каталога."};
    }
    if (active.empty())
        throw Problem{404, "У преподавателя пока нет активных предметов."};
    string original = readOne(ReadModel::TutorOriginalSubject, {tutor})[0];
    for (const Row& subject : active)
        if (subject[0] == original)
            return original;
    return active[0][0];
}
Row School::publicTutor(const string& tutor, const string& subject) {
    Row row = readOne(ReadModel::PublicTutor, {tutor});
    row[5] = teachingSubject(tutor, subject);
    row[2] = readOne(ReadModel::SubjectTitle, {row[5]})[0];
    return row;
}
Rows School::publicTutors(const string& subject) {
    if (!subject.empty())
        readOne(ReadModel::VisibleSubjectExists, {subject});
    Rows result;
    for (const Row& row : read(ReadModel::PublicTutors)) {
        auto subjects = publicSubjects(row[0]);
        if (subjects.empty())
            continue;
        bool matches = subject.empty();
        for (const Row& s : subjects)
            if (s[0] == subject)
                matches = true;
        if (!matches)
            continue;
        Row copy = publicTutor(row[0], subject);
        if (subject.empty()) {
            copy[2] = "";
            for (const Row& s : subjects) {
                if (!copy[2].empty())
                    copy[2] += ", ";
                copy[2] += s[1];
            }
        }
        result.push_back(copy);
    }
    return result;
}
bool School::processCatalog(int user, Form& f, UserRole role) {
    string action = f["action"];
    if (action == "deletesubject") {
        if (role != UserRole::Admin)
            throw Problem{403, "Доступно только администратору."};
        string id = to_string(integer(f["subject_id"]));
        readOne(ReadModel::SubjectExists, {id});
        orm->retireSubject(integer(id));
        return true;
    }
    if (action == "deletetutor") {
        if (role != UserRole::Admin)
            throw Problem{403, "Доступно только администратору."};
        string tutor = to_string(integer(f["tutor"]));
        readOne(ReadModel::TutorExists, {tutor});
        orm->retireTutor(integer(tutor));
        return true;
    }
    if (action == "attachstudent" || action == "detachstudent") {
        if (role != UserRole::Admin)
            throw Problem{403, "Доступно только администратору."};
        string student = to_string(integer(f["student"])), tutor = to_string(integer(f["tutor"]));
        readOne(ReadModel::StudentExists, {student});
        readOne(ReadModel::TutorExists, {tutor});
        if (action == "attachstudent") {
            publicTutor(tutor);
            orm->attachStudent(integer(student), integer(tutor));
        } else
            orm->detachStudent(integer(student), integer(tutor));
        return true;
    }
    if (action == "editownprofile") {
        if (role != UserRole::Tutor)
            throw Problem{403, "Доступно только преподавателю."};
        string tutor = to_string(user), name = cleanTitle(f["name"]);
        int years = integer(f["years"]);
        if (years < 0 || years > 80 || f["about"].size() > 4000)
            throw Problem{400, "Проверьте стаж и описание."};
        orm->renameUser(integer(tutor), name);
        orm->editTutorProfile(integer(tutor), years, f["about"]);
        saveTutorPhoto(tutor, f);
        return true;
    }
    if (action != "newsubject" && action != "renamesubject" && action != "hidesubject" &&
        action != "restoresubject" && action != "assignsubject" && action != "unassignsubject" &&
        action != "edittutor")
        return false;
    if (role != UserRole::Admin)
        throw Problem{403, "Управлять предметами и репетиторами может только администратор."};
    if (action == "newsubject" || action == "renamesubject") {
        string title = cleanTitle(f["title"]), id;
        if (action == "renamesubject") {
            id = to_string(integer(f["subject_id"]));
            readOne(ReadModel::SubjectExists, {id});
        }
        for (const Row& s : read(ReadModel::AllSubjects))
            if (titleKey(s[1]) == titleKey(title) && s[0] != id) {
                if (action == "newsubject") {
                    if (!read(ReadModel::RetiredSubject, {s[0]}).empty())
                        throw Problem{409,
                                      "Предмет окончательно удалён. Используйте другое название."};
                    orm->setSubjectHidden(integer(s[0]), false);
                    return true;
                }
                throw Problem{409, "Предмет с таким названием уже существует."};
            }
        if (action == "newsubject")
            orm->addSubject(title);
        else
            orm->renameSubject(integer(id), title);
        return true;
    }
    if (action == "hidesubject" || action == "restoresubject") {
        string id = to_string(integer(f["subject_id"]));
        readOne(ReadModel::ActiveSubjectExists, {id});
        orm->setSubjectHidden(integer(id), action == "hidesubject");
        return true;
    }
    string tutor = to_string(integer(f["tutor"]));
    readOne(ReadModel::CatalogTutor, {tutor});
    if (action == "edittutor") {
        string name = cleanTitle(f["name"]);
        int years = integer(f["years"]);
        if (years > 80 || f["about"].size() > 4000)
            throw Problem{400, "Проверьте стаж и описание преподавателя."};
        orm->renameUser(integer(tutor), name);
        orm->editTutorProfile(integer(tutor), years, f["about"]);
        saveTutorPhoto(tutor, f);
        return true;
    }
    string subject = to_string(integer(f["subject_id"]));
    readOne(ReadModel::SubjectExists, {subject});
    if (action == "assignsubject") {
        readOne(ReadModel::VisibleSubjectExists, {subject});
        orm->assignSubject(integer(tutor), integer(subject));
    } else
        orm->unassignSubject(integer(tutor), integer(subject));
    return true;
}

namespace {
string encodePhoto(const string& bytes) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    for (size_t i = 0; i < bytes.size(); i += 3) {
        unsigned int a = static_cast<unsigned char>(bytes[i]);
        unsigned int b = i + 1 < bytes.size() ? static_cast<unsigned char>(bytes[i + 1]) : 0;
        unsigned int c = i + 2 < bytes.size() ? static_cast<unsigned char>(bytes[i + 2]) : 0;
        unsigned int bits = (a << 16) | (b << 8) | c;
        out += alphabet[(bits >> 18) & 63];
        out += alphabet[(bits >> 12) & 63];
        out += i + 1 < bytes.size() ? alphabet[(bits >> 6) & 63] : '=';
        out += i + 2 < bytes.size() ? alphabet[bits & 63] : '=';
    }
    return out;
}
string photoMime(const string& bytes) {
    if (bytes.size() > 2 * 1024 * 1024)
        throw Problem{413, "Фотография должна быть не больше 2 МБ."};
    auto byte = [&](size_t i) { return static_cast<unsigned char>(bytes[i]); };
    auto validSize = [](unsigned int width, unsigned int height) {
        if (width == 0 || height == 0 || width > 4096 || height > 4096)
            throw Problem{400, "Выберите фотографию размером до 4096 × 4096 пикселей."};
    };
    if (bytes.size() >= 45 && bytes.compare(0, 8, string("\x89PNG\r\n\x1a\n", 8)) == 0 &&
        bytes.compare(8, 8, string("\0\0\0\x0dIHDR", 8)) == 0 &&
        bytes.compare(bytes.size() - 12, 12, string("\0\0\0\0IEND\xae\x42\x60\x82", 12)) == 0) {
        auto number = [&](size_t i) {
            return (unsigned(byte(i)) << 24) | (unsigned(byte(i + 1)) << 16) |
                   (unsigned(byte(i + 2)) << 8) | byte(i + 3);
        };
        validSize(number(16), number(20));
        return "image/png";
    }
    if (bytes.size() >= 12 && byte(0) == 0xff && byte(1) == 0xd8 &&
        byte(bytes.size() - 2) == 0xff && byte(bytes.size() - 1) == 0xd9) {
        size_t pos = 2;
        while (pos + 1 < bytes.size()) {
            if (byte(pos++) != 0xff)
                break;
            while (pos < bytes.size() && byte(pos) == 0xff)
                ++pos;
            if (pos >= bytes.size())
                break;
            unsigned marker = byte(pos++);
            if (marker == 0xda || marker == 0xd9)
                break;
            if (marker == 0x01 || (marker >= 0xd0 && marker <= 0xd7))
                continue;
            if (pos + 2 > bytes.size())
                break;
            size_t length = (unsigned(byte(pos)) << 8) | byte(pos + 1);
            if (length < 2 || length > bytes.size() - pos)
                break;
            bool frame = marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 &&
                         marker != 0xcc;
            if (frame && length >= 8) {
                unsigned height = (unsigned(byte(pos + 3)) << 8) | byte(pos + 4);
                unsigned width = (unsigned(byte(pos + 5)) << 8) | byte(pos + 6);
                validSize(width, height);
                return "image/jpeg";
            }
            pos += length;
        }
    }
    throw Problem{400, "Выберите корректную фотографию JPG или PNG."};
}
} // namespace
void School::saveTutorPhoto(const string& tutor, const Form& form) {
    auto uploaded = form.find("_photo_bytes"), remove = form.find("remove_photo");
    bool hasPhoto = uploaded != form.end() && !uploaded->second.empty();
    bool erase = remove != form.end() && remove->second == "1";
    if (erase && hasPhoto)
        throw Problem{400, "Выберите замену фотографии или её удаление."};
    if (erase) {
        orm->removePhoto(integer(tutor));
        return;
    }
    if (!hasPhoto)
        return;
    string mime = photoMime(uploaded->second);
    orm->savePhoto(integer(tutor), mime, encodePhoto(uploaded->second));
}
