#include "school.hpp"
#include <iostream>
#include <stdexcept>
#include <filesystem>
#include <chrono>
using namespace std;
static void check(bool passed,const string& name) {if(!passed)throw runtime_error("FAIL: "+name);cout<<"OK  "<<name<<endl;}
int runCatalogTests() {
    School s(":memory:");
    auto denied=[&](int user,Form f,int code){try{s.act(user,f);}catch(const Problem& p){return p.code==code;}return false;};
    for(int user:{0,101,8})check(denied(user,{{"action","newsubject"},{"title","Логика"}},403) && denied(user,{{"action","assignsubject"},{"tutor","8"},{"subject_id","1"}},403) && denied(user,{{"action","hidesubject"},{"subject_id","1"}},403) && denied(user,{{"action","edittutor"},{"tutor","8"},{"name","Другое имя"},{"years","1"}},403),"Роль "+to_string(user)+" не управляет каталогом прямым вызовом сервера");
    check(s.query("SELECT id FROM subjects WHERE title IN ('Астрономия','ИЗО','Музыка')").empty(),"В новой базе нет астрономии, ИЗО и музыки");
    s.act(200,{{"action","newsubject"},{"title","  Логика  "}});
    string id=s.one("SELECT id FROM subjects WHERE title='Логика'")[0];
    check(s.publicTutors(id).empty() && s.one("SELECT count(*) FROM subjects WHERE id=?",{id})[0]=="1","Предмет без репетитора можно добавить и показать отдельно");
    s.act(200,{{"action","newsubject"},{"title","ЛОГИКА"}});
    check(s.one("SELECT count(*) FROM subjects WHERE title='Логика'")[0]=="1","Разный регистр русского названия не создаёт дубликат");
    check(denied(200,{{"action","renamesubject"},{"subject_id",id},{"title","математика"}},409) && denied(200,{{"action","newsubject"},{"title","  "}},400),"Пустое название и переименование в существующий предмет отклонены");
    s.act(0,{{"action","inquire"},{"name","Тестовый родитель"},{"phone","79000000071"},{"goal","Нужна логика"},{"subject_id",id}});
    check(s.one("SELECT subject_id,ifnull(tutor,'') FROM leads WHERE id=1")==Row{id,""},"Заявка на пустой предмет сохраняет предмет без вымышленного репетитора");
    s.act(200,{{"action","assignsubject"},{"tutor","8"},{"subject_id",id}});
    s.act(200,{{"action","assignsubject"},{"tutor","8"},{"subject_id","1"}});
    s.act(200,{{"action","assignsubject"},{"tutor","8"},{"subject_id","1"}});
    check(s.publicSubjects("8").size()==3 && s.publicTutors(id).size()==1 && s.one("SELECT count(*) FROM tutor_subject_links WHERE tutor=8 AND subject=1")[0]=="1","Несколько предметов закрепляются за одним репетитором без дубликатов");
    check(s.quotePackage("8","single",1,0,"1").baseRub==1500 && s.quotePackage("8","single",1,0,id).baseRub==1000,"Цена определяется выбранным предметом преподавателя");
    s.act(8,{{"action","addslot"},{"day",dateAfter(2)},{"hour","20:00"}});
    string slot=s.freeSlots("8")[0][0];
    s.act(200,{{"action","confirmlead"},{"id","1"},{"slot",slot},{"subject_id",id},{"student","101"}});
    check(s.one("SELECT subject_id FROM trial_lessons WHERE lead=1")[0]==id,"Администратор назначает пробное по нужному предмету");
    s.act(200,{{"action","newpackage"},{"operation_key","catalog-subject"},{"student","101"},{"tutor","8"},{"subject_id",id},{"format","single"},{"quantity","5"},{"base_rub","1000"}});
    s.act(200,{{"action","newlesson"},{"student","101"},{"tutor","8"},{"subject_id","1"},{"format","single"},{"day",dateAfter(-1)},{"hour","18:00"},{"duration","60"}});
    check(denied(8,{{"action","finishlesson"},{"id","1"},{"result","completed"},{"charge","yes"}},409) && s.one("SELECT remaining FROM subscription_balances")[0]=="5","Абонемент по логике не списывается за математику того же преподавателя");
    s.act(200,{{"action","newlesson"},{"student","101"},{"tutor","8"},{"subject_id",id},{"format","single"},{"day",dateAfter(-1)},{"hour","19:00"},{"duration","60"}});
    s.act(200,{{"action","unassignsubject"},{"tutor","8"},{"subject_id",id}});
    s.act(200,{{"action","hidesubject"},{"subject_id",id}});
    s.act(8,{{"action","finishlesson"},{"id","2"},{"result","completed"},{"charge","yes"}});
    check(s.one("SELECT remaining FROM subscription_balances")[0]=="4" && s.one("SELECT subject_id FROM trial_lessons WHERE lead=1")[0]==id,"Открепление и скрытие не мешают завершить старое занятие и сохраняют предмет истории");
    check(denied(0,{{"action","inquire"},{"name","Тест"},{"phone","79000000072"},{"goal","Заявка"},{"subject_id",id}},404),"Устаревшая форма не принимает заявку на скрытый предмет");
    s.act(200,{{"action","newsubject"},{"title","логика"}});
    check(s.publicTutors(id).empty() && s.one("SELECT hidden FROM subject_visibility WHERE subject=?",{id})[0]=="0","Повторное добавление возвращает прежний предмет без восстановления откреплённых связей");
    s.act(200,{{"action","assignsubject"},{"tutor","8"},{"subject_id",id}});
    s.act(200,{{"action","hidetutor"},{"tutor","8"}});
    check(s.publicTutors(id).empty() && !s.publicSubjects().empty() && s.one("SELECT count(*) FROM trial_lessons")[0]=="1","Удаление последнего репетитора оставляет предмет и историю");
    s.act(200,{{"action","restoretutor"},{"tutor","8"}});
    check(s.publicTutors(id).size()==1,"Возврат репетитора возвращает его активные предметы");
    s.act(200,{{"action","newtutor"},{"name","Тестовый педагог"},{"subject_id",id},{"years","3"},{"about","Тестовое описание"}});
    string tutor=s.one("SELECT id FROM users WHERE name='Тестовый педагог'")[0];
    check(s.publicTutor(tutor,id)[1]=="Тестовый педагог","Добавленный администратором преподаватель сразу связан с выбранным предметом");
    s.act(200,{{"action","edittutor"},{"tutor",tutor},{"name","Новое имя"},{"years","4"},{"about","Обновлено"}});
    check(s.publicTutor(tutor,id)[1]=="Новое имя","Редактирование карточки применяется в публичном каталоге");
    s.act(200,{{"action","unassignsubject"},{"tutor",tutor},{"subject_id",id}});
    check(s.publicTutors(id).size()==1,"Открепление единственного предмета скрывает только соответствующего преподавателя");
    auto file=filesystem::temp_directory_path()/("catalog-check-"+to_string(chrono::steady_clock::now().time_since_epoch().count())+".db");
    struct Cleanup {filesystem::path p;~Cleanup(){error_code ec;filesystem::remove(p,ec);}} cleanup{file};
    {School db(file.u8string().c_str());db.act(200,{{"action","hidesubject"},{"subject_id","1"}});db.act(200,{{"action","unassignsubject"},{"tutor","8"},{"subject_id","7"}});}
    {School db(file.u8string().c_str());check(db.one("SELECT hidden FROM subject_visibility WHERE subject=1")[0]=="1" && db.publicSubjects("8").empty(),"Перезапуск сохраняет скрытие и открепление, стартовые данные не возвращают их");}
    cout<<"Проверки управления каталогом пройдены."<<endl;return 0;
}
