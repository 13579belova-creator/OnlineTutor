-- Все профили и портреты вымышлены. Запускается при открытии базы.
BEGIN;
CREATE TABLE IF NOT EXISTS users(
 id INTEGER PRIMARY KEY, role TEXT NOT NULL CHECK(role IN ('student','tutor','admin')),
 name TEXT NOT NULL, grade INTEGER CHECK(grade BETWEEN 1 AND 11)
);
CREATE TABLE IF NOT EXISTS subjects(id INTEGER PRIMARY KEY, title TEXT NOT NULL UNIQUE);
CREATE TABLE IF NOT EXISTS tutor_subjects(
 tutor INTEGER PRIMARY KEY REFERENCES users(id), subject INTEGER NOT NULL REFERENCES subjects(id),
 years INTEGER NOT NULL CHECK(years>=0), about TEXT NOT NULL
);
INSERT OR IGNORE INTO users VALUES
(1,'tutor','Анна Белова',NULL),
(2,'tutor','Михаил Орлов',NULL),
(3,'tutor','Дарья Соколова',NULL),
(4,'tutor','Артём Левин',NULL),
(5,'tutor','Алина Ким',NULL),
(6,'tutor','Илья Миронов',NULL),
(7,'tutor','Мария Власова',NULL),
(8,'tutor','Софья Русакова',NULL),
(9,'tutor','Никита Елисеев',NULL),
(10,'tutor','Елена Воронова',NULL),
(11,'tutor','Игорь Белов',NULL),
(12,'tutor','Полина Крылова',NULL),
(13,'tutor','Вера Карпова',NULL),
(17,'tutor','Виктор Авдеев',NULL),
(18,'tutor','Ольга Егорова',NULL),
(19,'tutor','Матвей Попов',NULL),
(20,'tutor','Лариса Иванова',NULL),
(21,'tutor','Ирина Жукова',NULL),
(22,'tutor','Сергей Волков',NULL),
(101,'student','Саша',10),
(102,'student','Дима',9),
(200,'admin','Администратор',NULL);
INSERT OR IGNORE INTO subjects VALUES
(1,'Математика'),
(2,'Физика'),
(3,'Английский язык'),
(4,'Информатика'),
(5,'Русский язык'),
(6,'Химия'),
(7,'Биология'),
(8,'История'),
(9,'Обществознание'),
(10,'География'),
(11,'Литература'),
(12,'Начальная школа'),
(16,'Труд (технология)'),
(17,'Окружающий мир'),
(18,'Физкультура'),
(19,'Немецкий язык'),
(20,'Французский язык'),
(21,'ОБЗР');
INSERT OR IGNORE INTO tutor_subjects VALUES
(1,1,7,'Разберём геометрию на рисунках и научимся решать задачи с параметром.'),
(2,2,9,'Начнём с опыта, выведем формулу и проверим единицы измерения.'),
(3,3,6,'С первого занятия будем говорить по-английски и тренировать произношение.'),
(4,4,5,'Напишем первые программы на Python и разберём задачи на алгоритмы.'),
(5,5,8,'Научимся строить аргументы и писать сочинения по критериям экзамена.'),
(6,1,4,'Закроем пробелы в алгебре и научимся проверять решение.'),
(7,6,7,'Научимся расставлять коэффициенты и решать расчётные задачи.'),
(8,7,9,'Свяжем работу клетки с процессами в организме.'),
(9,8,6,'Соберём события в хронологию и научимся читать источники.'),
(10,9,5,'Разберём право и экономику на примерах из жизни.'),
(11,10,8,'Будем читать карты и объяснять климат разных регионов.'),
(12,11,4,'Разберём героев и научимся подбирать цитаты для сочинения.'),
(13,12,7,'Чтение, счёт и домашние задания для младших школьников.'),
(17,16,8,'От эскиза до защиты школьного проекта.'),
(18,17,4,'Будем наблюдать за природой и вести дневник открытий.'),
(19,18,7,'Разберём теорию предмета и правила спортивных игр.'),
(20,19,9,'Поработаем над порядком слов и разговорной речью.'),
(21,20,6,'Научимся понимать речь на слух и вести диалог.'),
(22,21,5,'Разберём темы школьной программы и тренировочные задания.');

-- Ученик подаёт заявку без даты. Время появится после решения администратора.
CREATE TABLE IF NOT EXISTS applications(
 id INTEGER PRIMARY KEY,
 student INTEGER NOT NULL REFERENCES users(id), tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 grade INTEGER NOT NULL CHECK(grade BETWEEN 1 AND 11),
 kind TEXT NOT NULL CHECK(kind IN ('single','oge','ege')), wish TEXT NOT NULL,
 day TEXT, hour TEXT,
 status TEXT NOT NULL DEFAULT 'waiting' CHECK(status IN ('waiting','confirmed','cancelled','visited','missed')),
 payment INTEGER REFERENCES payments(id),
 CHECK((status='visited') = (payment IS NOT NULL)),
 CHECK(status IN ('waiting','cancelled') OR (day IS NOT NULL AND hour IS NOT NULL))
);
-- Не разрешаем две активные заявки одного ученика к одному преподавателю без назначенной даты.
CREATE UNIQUE INDEX IF NOT EXISTS once_only ON applications(student,tutor,kind) WHERE status='waiting';
-- Занятия начинаются в целый час и длятся 60 минут.
CREATE UNIQUE INDEX IF NOT EXISTS no_overlap ON applications(student,day,hour) WHERE status<>'cancelled';

CREATE TABLE IF NOT EXISTS payments(
 id INTEGER PRIMARY KEY, student INTEGER NOT NULL REFERENCES users(id), tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 kind TEXT NOT NULL CHECK(kind IN ('single','oge','ege')), quantity INTEGER NOT NULL CHECK(quantity IN (1,4,8)),
 amount INTEGER NOT NULL CHECK(amount>0), created TEXT NOT NULL DEFAULT (datetime('now','localtime'))
);
-- У каждого платежа остаток равен количеству оплаченных уроков за вычетом посещений.
CREATE VIEW IF NOT EXISTS credits AS
 SELECT p.*, p.quantity-(SELECT COUNT(*) FROM applications a WHERE a.payment=p.id) AS left_count FROM payments p;
-- Каталог из трёх связанных таблиц.
CREATE VIEW IF NOT EXISTS catalog AS
 SELECT t.tutor,u.name,s.title,t.years,t.about,t.subject
 FROM tutor_subjects t JOIN users u ON u.id=t.tutor JOIN subjects s ON s.id=t.subject;
-- Одна строка содержит всё необходимое для показа заявки в кабинете.
CREATE VIEW IF NOT EXISTS journal AS
 SELECT a.id,a.student,a.tutor,a.kind,a.status,a.day,a.hour,a.grade,u.name AS pupil,t.name,t.title,
 (SELECT IFNULL(SUM(left_count),0) FROM credits c WHERE c.student=a.student AND c.tutor=a.tutor AND c.kind=a.kind) AS balance,a.wish
 FROM applications a JOIN users u ON u.id=a.student JOIN catalog t ON t.tutor=a.tutor;
COMMIT;
