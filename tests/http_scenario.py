# Functional HTTP checks. Only a temporary DB and fictional accounts are used.
from urllib.request import build_opener,HTTPCookieProcessor,Request
from urllib.error import HTTPError
from urllib.parse import urlencode
from http.cookiejar import CookieJar
from pathlib import Path
from contextlib import closing
import re,sqlite3,sys,subprocess,tempfile,shutil,os,hashlib,secrets,datetime,base64
if hasattr(sys.stdout, 'reconfigure'):
 sys.stdout.reconfigure(encoding='utf-8', errors='backslashreplace')
project=Path(__file__).resolve().parent.parent
if len(sys.argv)!=2:
 raise SystemExit('Usage: python tests/http_scenario.py PATH_TO_SCHOOL_EXE')
exe=Path(sys.argv[1]).resolve()
if not exe.is_file():raise SystemExit('Build the application first: '+str(exe))
with tempfile.TemporaryDirectory(prefix='onlineTutor-http-') as temporary:
 fixture=Path(temporary)
 shutil.copytree(project/'data',fixture/'data');shutil.copytree(project/'web',fixture/'web')
 with closing(sqlite3.connect(fixture/'school.db')) as db, db:
  db.execute('PRAGMA foreign_keys=ON')
  db.executescript((fixture/'data/demo.sql').read_text(encoding='utf-8'))
  for migration in sorted((fixture/'data').glob('[0-9]*.sql')):db.executescript(migration.read_text(encoding='utf-8'))
  # Existing lesson scenarios explicitly opt into fictional fixture tutors.
  db.execute('UPDATE tutor_visibility SET hidden=0')
  for user,phone in [(200,'79000000051'),(8,'79000000052')]:
   salt=secrets.token_hex(32)
   encoded=hashlib.pbkdf2_hmac('sha256',b'Only for isolated HTTP checks 2026!',bytes.fromhex(salt),600000).hex()
   db.execute('INSERT INTO credentials(user,phone,salt,password_hash,iterations) VALUES(?,?,?,?,?)',(user,phone,salt,encoded,600000))
  day=str(datetime.date.today()+datetime.timedelta(days=2))
  db.executemany('INSERT INTO availability(tutor,day,hour) VALUES(8,?,?)',[(day,'20:00'),(day,'20:30')])
 environment=dict(os.environ);environment.pop('ONLINETUTOR_DEMO',None)
 process=subprocess.Popen([str(exe),'--no-browser'],cwd=fixture,env=environment,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,encoding='utf-8')
 try:
  first=process.stdout.readline();address=process.stdout.readline().strip()
  if not address.startswith('http://127.0.0.1:'):raise RuntimeError('Test server did not start: '+first+address)
  BASE=address.rstrip('/')
  results=[]
  class Client:
   def __init__(self):self.jar=CookieJar();self.http=build_opener(HTTPCookieProcessor(self.jar))
   def get(self,path):
    try:
     with self.http.open(BASE+path) as r:return r.status,r.read().decode(),r.geturl()
    except HTTPError as r:return r.code,r.read().decode(),r.geturl()
   def post(self,data):
    data=dict(data)
    if '_csrf' not in data:
     data['_csrf']=next((c.value for c in self.jar if c.name=='ot_csrf'),'')
    req=Request(BASE+'/action',data=urlencode(data).encode(),headers={'Origin':BASE})
    try:
     with self.http.open(req) as r:return r.status,r.read().decode(),r.geturl()
    except HTTPError as r:return r.code,r.read().decode(),r.geturl()
   def upload(self,data,content,filename='photo.png',mime='image/png'):
    data=dict(data)
    if '_csrf' not in data:data['_csrf']=next((c.value for c in self.jar if c.name=='ot_csrf'),'')
    boundary='onlineTutor'+secrets.token_hex(12)
    parts=[]
    for key,value in data.items():
     parts.append(('--'+boundary+'\r\nContent-Disposition: form-data; name="'+key+'"\r\n\r\n'+str(value)+'\r\n').encode())
    parts.append(('--'+boundary+'\r\nContent-Disposition: form-data; name="photo"; filename="'+filename+'"\r\nContent-Type: '+mime+'\r\n\r\n').encode()+content+b'\r\n')
    parts.append(('--'+boundary+'--\r\n').encode())
    req=Request(BASE+'/action',data=b''.join(parts),headers={'Origin':BASE,'Content-Type':'multipart/form-data; boundary='+boundary})
    try:
     with self.http.open(req) as r:return r.status,r.read().decode(),r.geturl()
    except HTTPError as r:return r.code,r.read().decode(),r.geturl()
  def check(result,name):
   if not result:raise AssertionError(name)
   results.append('OK  '+name)
   print(results[-1])
  visitor=Client();code,body,_=visitor.get('/')
  check(code==200 and 'onlineTutor' in body and "class='teacher-card'" not in body,'Главная onlineTutor открывается без карточек репетиторов')
  code,body,_=visitor.get('/?view=desk&u=200')
  check(code==200 and 'type=\'password\'' in body and 'УПРАВЛЕНИЕ ШКОЛОЙ' not in body,'Параметр u=200 не открывает административный кабинет')
  code,_,_=visitor.post({'action':'hidetutor','u':'200','tutor':'8'})
  check(code==403,'Посетитель не удаляет преподавателя через подставленный u')
  code,_,_=visitor.post({'action':'inquire','name':'Test','phone':'79000000061','goal':'Test','_csrf':'wrong'})
  check(code==403,'Неверный CSRF отклонён')
  password='Only for isolated HTTP checks 2026!'
  student=Client();student.get('/?view=register')
  code,body,_=student.post({'action':'register','name':'HTTP test learner','phone':'79000000061','password':password,'password_again':password,'role':'admin','u':'200'})
  check(code==200 and 'ЛИЧНЫЙ КАБИНЕТ' in body and 'УПРАВЛЕНИЕ ШКОЛОЙ' not in body,'Регистрация через HTTP создаёт обычный кабинет')
  session=next(c for c in student.jar if c.name=='ot_session')
  check('HttpOnly' in session._rest and session._rest.get('SameSite')=='Strict','Cookie сеанса имеет HttpOnly и SameSite=Strict')
  code,body,_=student.get('/?view=desk&u=200')
  check('УПРАВЛЕНИЕ ШКОЛОЙ' not in body,'После входа u не меняет пользователя сеанса')
  code,body,_=visitor.get('/?view=tutor&t=8')
  check('30 минут' in body and '20:30' in body,'Посетитель видит 30-минутное бесплатное пробное и получасовое время')
  slot=re.search(r"data-slot='(\d+)' data-label='[^']*20:30",body).group(1)
  code,body,_=visitor.post({'action':'inquire','name':'HTTP test parent','phone':'79000000062','goal':'HTTP biology test','tutor':'8','slot':slot})
  check(code==200 and 'ЗАЯВКА ПОЛУЧЕНА' in body,'Публичная форма сохраняет заявку и показывает подтверждение')
  admin=Client();admin.get('/?view=login');code,body,_=admin.post({'action':'login','phone':'79000000051','password':password})
  check(code==200 and 'HTTP biology test' in body and 'УПРАВЛЕНИЕ ШКОЛОЙ' in body,'Вошедший администратор видит данные единой заявки')
  portrait=base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+a0BsAAAAASUVORK5CYII=')
  photo_form={'action':'newtutor','name':'HTTP photo tutor','subject_id':'1','years':'2','about':'Temporary photo fixture'}
  code,_,_=student.upload(photo_form,portrait)
  check(code==403,'HTTP: ученик не загружает фотографию преподавателя')
  code,_,_=admin.upload(photo_form,portrait)
  check(code==200,'HTTP: администратор создаёт преподавателя с фотографией через multipart')
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   pictured=db.execute("select id from users where name='HTTP photo tutor'").fetchone()[0]
   saved=db.execute('select mime,data_base64 from tutor_photos where tutor=?',(pictured,)).fetchone()
  code,body,_=visitor.get('/?view=tutor&t='+str(pictured))
  check(code==200 and 'data:image/png;base64,'+base64.b64encode(portrait).decode() in body,'HTTP: загруженный портрет виден в публичной карточке')
  edit_photo={'action':'edittutor','tutor':str(pictured),'name':'HTTP photo tutor','years':'3','about':'Edited'}
  admin.post(edit_photo)
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   check(db.execute('select mime,data_base64 from tutor_photos where tutor=?',(pictured,)).fetchone()==saved,'HTTP: редактирование без файла не удаляет портрет')
  invalid=dict(photo_form,name='HTTP invalid photo')
  code,_,_=admin.upload(invalid,b'<svg onload="alert(1)"/>',filename='fake.jpg',mime='image/jpeg')
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   check(code==400 and db.execute("select count(*) from users where name='HTTP invalid photo'").fetchone()[0]==0,'HTTP: поддельное изображение отклонено без частичной карточки')
  code,_,_=admin.upload(invalid,b'x'*(2*1024*1024+1))
  check(code==413,'HTTP: слишком большой файл отклонён')
  edit_photo['remove_photo']='1';admin.post(edit_photo)
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   check(db.execute('select count(*) from tutor_photos where tutor=?',(pictured,)).fetchone()[0]==0,'HTTP: администратор удаляет загруженную фотографию')
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   learner=db.execute("select user from credentials where phone='79000000061'").fetchone()[0]
   lead=db.execute("select id from leads where goal='HTTP biology test'").fetchone()[0]
  code,body,_=admin.post({'action':'confirmlead','id':lead,'slot':slot,'student':learner})
  check(code==200 and 'Пробное назначено' in body,'Администратор подтверждает пробное и связывает его с зарегистрированным кабинетом')
  code,body,_=student.get('/?view=desk')
  check('HTTP biology test' in body and '30 минут' in body,'Ученик видит своё 30-минутное пробное после подтверждения')
  other=Client();other.get('/?view=register');other.post({'action':'register','name':'Other learner','phone':'79000000063','password':password,'password_again':password})
  code,body,_=other.get('/?view=desk&u='+str(learner))
  check('HTTP biology test' not in body,'Другой зарегистрированный пользователь не видит чужое занятие по u')
  code,body,_=visitor.get('/?view=tutor&t=8')
  check("data-slot='"+slot+"'" not in body,'Подтверждённое время скрыто из доступного расписания')
  old=session.value
  code,body,_=student.post({'action':'logout'})
  code,body,_=student.get('/?view=desk')
  check('ЛИЧНЫЙ КАБИНЕТ' in body and "type='password'" in body and 'HTTP biology test' not in body,'Выход закрывает кабинет')
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   check(db.execute('select count(*) from sessions where user=?',(learner,)).fetchone()[0]==0,'Выход удаляет сеанс на сервере')
  code,body,_=student.post({'action':'login','phone':'79000000061','password':password})
  check(code==200 and 'HTTP biology test' in body,'Повторный вход восстанавливает доступ к своему расписанию')
  # New paid lessons and package workflow through authenticated HTTP.
  code,body,_=admin.get('/?view=desk&tab=packages')
  operation=re.search(r"name='operation_key' value='([^']+)'",body).group(1)
  record={'action':'newpackage','operation_key':operation,'student':str(learner),'tutor':'8','format':'single','quantity':'5','base_rub':'1000','discount':'99'}
  code,body,_=admin.post(record)
  check(code==200 and '4750 ₽' in body,'HTTP: пакет из пяти занятий рассчитан сервером со скидкой 5%')
  admin.post(record)
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   check(db.execute('select count(*) from subscriptions where operation_key=?',(operation,)).fetchone()[0]==1,'HTTP: повтор учёта оплаты не создаёт дубликат')
   check(db.execute('select discount from subscriptions where operation_key=?',(operation,)).fetchone()[0]==5,'HTTP: подставленная клиентом скидка не принимается')
  yesterday=__import__('datetime').date.today()-__import__('datetime').timedelta(days=2)
  code,body,_=admin.post({'action':'newlesson','student':str(learner),'tutor':'8','format':'single','day':str(yesterday),'hour':'10:00','duration':'60'})
  check(code==200,'HTTP: администратор назначает регулярное занятие')
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   lessonId=db.execute('select max(id) from lessons').fetchone()[0]
  teacher=Client();teacher.get('/?view=login');teacher.post({'action':'login','phone':'79000000052','password':password})
  code,body,_=teacher.post({'action':'finishlesson','id':lessonId,'result':'completed','charge':'yes'})
  check(code==200 and 'Списано 1 занятие' in body,'HTTP: преподаватель явно отмечает проведённое занятие и списание')
  code,body,_=student.get('/?view=desk&tab=packages')
  check('4750 ₽' in body and '>4<small>' in body,'HTTP: остаток абонемента в кабинете ученика обновился до четырёх')
  code,body,_=admin.get('/?view=desk&tab=weekly&week='+str(yesterday))
  check(code==200 and 'Занятия преподавателей за неделю' in body and 'Софья Русакова' in body,'HTTP: администратору доступен недельный отчёт преподавателей')
  code,body,_=teacher.get('/?view=desk&tab=weekly&u=200')
  check('Занятия преподавателей за неделю' not in body,'HTTP: преподаватель не получает отчёт администратора через параметр u')
  # Catalog administration: actual sessions, CSRF, empty subjects and many-to-many links.
  code,body,_=visitor.get('/?view=subjects')
  check(code==200 and all(x not in body for x in ('Астрономия','ИЗО','Музыка')),'HTTP: лишние предметы отсутствуют в публичном списке')
  for client,label in [(visitor,'посетитель'),(student,'ученик'),(teacher,'репетитор')]:
   code,_,_=client.post({'action':'newsubject','title':'HTTP forbidden','u':'200'})
   check(code==403,'HTTP: '+label+' не добавляет предмет подстановкой u')
  code,body,redirect=admin.post({'action':'newsubject','title':'HTTP логика'})
  check(code==200 and 'tab=subjects' in redirect and 'Сохранить название' in body,'HTTP: администратор добавляет предмет в своём разделе')
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:subject=str(db.execute("select id from subjects where title='HTTP логика'").fetchone()[0])
  code,body,_=visitor.get('/?view=subjects')
  check('HTTP логика' in body and 'Подбираем преподавателя' in body,'HTTP: предмет без репетитора виден с предложением оставить заявку')
  code,body,_=visitor.get('/?view=apply&subject_id='+subject)
  check("name='subject_id' value='"+subject+"'" in body and 'HTTP логика' in body,'HTTP: общая форма сохраняет выбранный предмет')
  code,body,_=visitor.post({'action':'inquire','name':'Catalog parent','phone':'79000000064','goal':'HTTP empty subject','subject_id':subject})
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:
   stored=db.execute("select subject_id,tutor from leads where goal='HTTP empty subject'").fetchone()
  check(code==200 and stored==(int(subject),None),'HTTP: заявка на пустой предмет сохраняется без преподавателя')
  code,body,_=admin.post({'action':'assignsubject','tutor':'8','subject_id':subject,'catalog_from':'subjects'})
  code,body,_=visitor.get('/?view=tutors&subject='+subject)
  check(code==200 and 'Софья Русакова' in body,'HTTP: назначение репетитора добавляет его в фильтр нового предмета')
  code,body,_=visitor.get('/?view=tutor&t=8&subject_id='+subject)
  check("name='subject_id'" in body and 'HTTP логика' in body,'HTTP: карточка и выбор времени учитывают дополнительный предмет')
  code,body,_=admin.post({'action':'renamesubject','subject_id':subject,'title':'HTTP логическое мышление'})
  check(code==200 and 'HTTP логическое мышление' in body,'HTTP: администратор переименовывает предмет')
  code,body,_=admin.post({'action':'newtutor','name':'HTTP новый педагог','subject_id':subject,'years':'2','about':'HTTP описание'})
  with closing(sqlite3.connect(fixture/'school.db')) as db, db:tutor=str(db.execute("select id from users where name='HTTP новый педагог'").fetchone()[0])
  check(code==200 and 'HTTP новый педагог' in body and 'Открепить' in body,'HTTP: новый репетитор создаётся из административной формы')
  code,_,_=admin.post({'action':'hidetutor','tutor':tutor})
  code,body,_=visitor.get('/?view=tutors&subject='+subject)
  check(code==200 and 'HTTP новый педагог' not in body and 'Софья Русакова' in body,'HTTP: удаление репетитора скрывает только его карточку')
  code,body,_=admin.post({'action':'hidesubject','subject_id':subject})
  code,body,_=visitor.get('/?view=subjects')
  check('HTTP логическое мышление' not in body,'HTTP: удаление предмета убирает его с публичного сайта')
  code,body,_=visitor.get('/?view=tutor&t=8&subject_id='+subject)
  check(code==404,'HTTP: прямая ссылка на скрытый предмет отклонена')
  code,_,_=admin.post({'action':'restoresubject','subject_id':subject})
  admin.post({'action':'unassignsubject','tutor':'8','subject_id':subject})
  code,body,_=visitor.get('/?view=tutors&subject='+subject)
  check(code==200 and 'Пока никого не нашли' in body,'HTTP: открепление оставляет предмет для заявок без репетитора')
  # Two running copies must not share a listening socket.
  second=subprocess.Popen([str(exe),'--no-browser'],cwd=fixture,env=environment,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,encoding='utf-8')
  try:
   second.stdout.readline();secondAddress=second.stdout.readline().strip()
   check(secondAddress.startswith('http://127.0.0.1:') and secondAddress.rstrip('/')!=BASE,'HTTP: две копии приложения используют разные порты')
  finally:
   second.terminate()
   try:second.wait(timeout=10)
   except subprocess.TimeoutExpired:second.kill();second.wait()
  report=project/'reports/http-tests.txt'
  report.parent.mkdir(exist_ok=True)
  report.write_text('HTTP checks: temporary isolated database, fictional credentials.\n'+str(len(results))+' checks passed.\n'+'\n'.join(results)+'\n',encoding='utf-8')
 finally:
  process.terminate()
  try:process.wait(timeout=10)
  except subprocess.TimeoutExpired:process.kill();process.wait()
