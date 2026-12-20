-- Images are stored with the database, never in the executable/static directories.
CREATE TABLE tutor_photos(
 tutor INTEGER PRIMARY KEY REFERENCES tutor_subjects(tutor),
 mime TEXT NOT NULL CHECK(mime IN ('image/jpeg','image/png')),
 data_base64 TEXT NOT NULL CHECK(length(data_base64)<=2796204)
);

-- Retire only unchanged fictional seed profiles. Keep appointments and accounts.
-- This runs once: a profile deliberately restored later stays restored.
INSERT INTO tutor_visibility(tutor,hidden)
 SELECT id,1 FROM users
 WHERE role='tutor' AND (id,name) IN ((1,'Анна Белова'),(2,'Михаил Орлов'),(3,'Дарья Соколова'),(4,'Артём Левин'),(5,'Алина Ким'),(6,'Илья Миронов'),(7,'Мария Власова'),(8,'Софья Русакова'),(9,'Никита Елисеев'),(10,'Елена Воронова'),(11,'Игорь Белов'),(12,'Полина Крылова'),(13,'Вера Карпова'),(17,'Виктор Авдеев'),(18,'Ольга Егорова'),(19,'Матвей Попов'),(20,'Лариса Иванова'),(21,'Ирина Жукова'),(22,'Сергей Волков'))
 ON CONFLICT(tutor) DO UPDATE SET hidden=1;
INSERT INTO schema_versions VALUES(6);
