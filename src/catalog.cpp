#include "school.hpp"
using namespace std;

namespace {
string cleanTitle(const string& raw) {
    string out;bool gap=false;
    for(unsigned char c:raw) {
        if(c==0 || (c<32 && c!='\t' && c!='\r' && c!='\n')) throw Problem{400,"Проверьте название предмета."};
        if(c==' ' || c=='\t' || c=='\r' || c=='\n') {if(!out.empty())gap=true;continue;}
        if(gap)out+=' ';out+=static_cast<char>(c);gap=false;
    }
    if(out.empty() || out.size()>240)throw Problem{400,"Укажите название предмета длиной до 60 букв."};
    return out;
}
// School titles use Russian and Latin letters. Avoid treating ASCII-only SQLite
// NOCASE as a Unicode comparison; keep display spelling and compare a separate key.
string titleKey(string value) {
    string out;
    for(size_t i=0;i<value.size();++i) {
        unsigned char c=value[i];
        if(c>='A' && c<='Z')out+=char(c+32);
        else if(c==0xd0 && i+1<value.size()) {
            unsigned char next=value[i+1];
            if(next==0x81) {out+=char(0xd1);out+=char(0x91);++i;}
            else if(next>=0x90 && next<=0x9f) {out+=char(0xd0);out+=char(next+32);++i;}
            else if(next>=0xa0 && next<=0xaf) {out+=char(0xd1);out+=char(next-32);++i;}
            else out+=value[i];
        } else out+=value[i];
    }
    return out;
}
}

Rows School::publicSubjects(const string& tutor) {
    return query("SELECT s.id,s.title,(SELECT count(*) FROM tutor_subject_links l WHERE l.subject=s.id AND NOT EXISTS(SELECT 1 FROM tutor_visibility v WHERE v.tutor=l.tutor AND v.hidden=1)) "
                 "FROM subjects s WHERE NOT EXISTS(SELECT 1 FROM subject_visibility v WHERE v.subject=s.id AND v.hidden=1) "
                 "AND (?='' OR EXISTS(SELECT 1 FROM tutor_subject_links l WHERE l.subject=s.id AND l.tutor=?)) ORDER BY s.title",{tutor,tutor});
}
string School::teachingSubject(const string& tutor,const string& requested) {
    auto active=publicSubjects(tutor);
    if(!requested.empty()) {
        string id=to_string(integer(requested));
        for(const Row& subject:active)if(subject[0]==id)return id;
        throw Problem{404,"Этот предмет не закреплён за преподавателем или удалён из каталога."};
    }
    if(active.empty())throw Problem{404,"У преподавателя пока нет активных предметов."};
    string original=one("SELECT subject FROM tutor_subjects WHERE tutor=?",{tutor})[0];
    for(const Row& subject:active)if(subject[0]==original)return original;
    return active[0][0];
}
Row School::publicTutor(const string& tutor,const string& subject) {
    Row row=one("SELECT c.* FROM catalog c WHERE c.tutor=? AND NOT EXISTS(SELECT 1 FROM tutor_visibility v WHERE v.tutor=c.tutor AND v.hidden=1)",{tutor});
    row[5]=teachingSubject(tutor,subject);
    row[2]=one("SELECT title FROM subjects WHERE id=?",{row[5]})[0];
    return row;
}
Rows School::publicTutors(const string& subject) {
    if(!subject.empty())one("SELECT id FROM subjects WHERE id=? AND NOT EXISTS(SELECT 1 FROM subject_visibility WHERE subject=? AND hidden=1)",{subject,subject});
    Rows result;
    for(const Row& row:query("SELECT c.* FROM catalog c WHERE NOT EXISTS(SELECT 1 FROM tutor_visibility v WHERE v.tutor=c.tutor AND v.hidden=1) ORDER BY c.tutor")) {
        auto subjects=publicSubjects(row[0]);
        if(subjects.empty())continue;
        bool matches=subject.empty();for(const Row& s:subjects)if(s[0]==subject)matches=true;
        if(!matches)continue;
        Row copy=publicTutor(row[0],subject);
        if(subject.empty()) {copy[2]="";for(const Row& s:subjects){if(!copy[2].empty())copy[2]+=", ";copy[2]+=s[1];}}
        result.push_back(copy);
    }
    return result;
}
bool School::processCatalog(int user,Form& f,const string& role) {
    string action=f["action"];
    if(action!="newsubject" && action!="renamesubject" && action!="hidesubject" && action!="restoresubject" && action!="assignsubject" && action!="unassignsubject" && action!="edittutor")return false;
    if(role!="admin")throw Problem{403,"Управлять предметами и репетиторами может только администратор."};
    if(action=="newsubject" || action=="renamesubject") {
        string title=cleanTitle(f["title"]),id;
        if(action=="renamesubject") {id=to_string(integer(f["subject_id"]));one("SELECT id FROM subjects WHERE id=?",{id});}
        for(const Row& s:query("SELECT id,title FROM subjects"))if(titleKey(s[1])==titleKey(title) && s[0]!=id) {
            if(action=="newsubject") {
                query("INSERT INTO subject_visibility(subject,hidden) VALUES(?,0) ON CONFLICT(subject) DO UPDATE SET hidden=0",{s[0]});
                return true;
            }
            throw Problem{409,"Предмет с таким названием уже существует."};
        }
        if(action=="newsubject")query("INSERT INTO subjects(title) VALUES(?)",{title});
        else query("UPDATE subjects SET title=? WHERE id=?",{title,id});
        return true;
    }
    if(action=="hidesubject" || action=="restoresubject") {
        string id=to_string(integer(f["subject_id"]));one("SELECT id FROM subjects WHERE id=?",{id});
        query("INSERT INTO subject_visibility(subject,hidden) VALUES(?,?) ON CONFLICT(subject) DO UPDATE SET hidden=excluded.hidden",{id,action=="hidesubject"?"1":"0"});
        return true;
    }
    string tutor=to_string(integer(f["tutor"]));one("SELECT tutor FROM catalog WHERE tutor=?",{tutor});
    if(action=="edittutor") {
        string name=cleanTitle(f["name"]);int years=integer(f["years"]);
        if(years>80 || f["about"].size()>4000)throw Problem{400,"Проверьте стаж и описание преподавателя."};
        query("UPDATE users SET name=? WHERE id=?",{name,tutor});
        query("UPDATE tutor_subjects SET years=?,about=? WHERE tutor=?",{to_string(years),f["about"],tutor});
        return true;
    }
    string subject=to_string(integer(f["subject_id"]));
    one("SELECT id FROM subjects WHERE id=?",{subject});
    if(action=="assignsubject") {
        one("SELECT id FROM subjects WHERE id=? AND NOT EXISTS(SELECT 1 FROM subject_visibility WHERE subject=? AND hidden=1)",{subject,subject});
        query("INSERT OR IGNORE INTO tutor_subject_links(tutor,subject) VALUES(?,?)",{tutor,subject});
    } else query("DELETE FROM tutor_subject_links WHERE tutor=? AND subject=?",{tutor,subject});
    return true;
}
