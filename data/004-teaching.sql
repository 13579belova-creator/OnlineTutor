CREATE TABLE subscriptions(
 id INTEGER PRIMARY KEY,
 operation_key TEXT NOT NULL UNIQUE,
 created_by INTEGER NOT NULL REFERENCES users(id),
 student INTEGER NOT NULL REFERENCES users(id),
 tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 format TEXT NOT NULL CHECK(format IN ('single','group','olympiad')),
 quantity INTEGER NOT NULL CHECK(quantity IN (1,5,10,15)),
 discount INTEGER NOT NULL,
 base_rub INTEGER NOT NULL CHECK(base_rub>0),
 amount_kopecks INTEGER NOT NULL CHECK(amount_kopecks>0),
 created TEXT NOT NULL DEFAULT (datetime('now')),
 CHECK(discount=CASE quantity WHEN 1 THEN 0 ELSE quantity END),
 CHECK(amount_kopecks=base_rub*quantity*(100-discount))
);
CREATE TABLE lessons(
 id INTEGER PRIMARY KEY,
 student INTEGER NOT NULL REFERENCES users(id),
 tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 format TEXT NOT NULL CHECK(format IN ('single','group','olympiad')),
 group_key TEXT NOT NULL DEFAULT '',
 day TEXT NOT NULL,hour TEXT NOT NULL,
 duration_minutes INTEGER NOT NULL CHECK(duration_minutes BETWEEN 15 AND 180),
 status TEXT NOT NULL DEFAULT 'scheduled' CHECK(status IN ('scheduled','cancel_requested','completed','cancelled')),
 cancel_at INTEGER,
 marked_by INTEGER REFERENCES users(id),
 marked_at INTEGER,
 note TEXT NOT NULL DEFAULT '',
 CHECK((format='group')=(length(group_key)>0)),
 CHECK((status IN ('completed','cancelled'))=(marked_by IS NOT NULL AND marked_at IS NOT NULL))
);
CREATE INDEX lessons_tutor_day ON lessons(tutor,day,hour);
CREATE INDEX lessons_student_day ON lessons(student,day,hour);
CREATE TABLE lesson_debits(
 lesson INTEGER PRIMARY KEY REFERENCES lessons(id),
 subscription INTEGER NOT NULL REFERENCES subscriptions(id),
 created TEXT NOT NULL DEFAULT (datetime('now'))
);
CREATE TRIGGER debit_scope BEFORE INSERT ON lesson_debits BEGIN
 SELECT CASE WHEN NOT EXISTS(
   SELECT 1 FROM lessons l JOIN subscriptions s ON s.id=NEW.subscription
   WHERE l.id=NEW.lesson AND l.student=s.student AND l.tutor=s.tutor AND l.format=s.format
 ) THEN RAISE(ABORT,'Subscription scope mismatch') END;
 SELECT CASE WHEN (SELECT count(*) FROM lesson_debits WHERE subscription=NEW.subscription)>=
 (SELECT quantity FROM subscriptions WHERE id=NEW.subscription)
 THEN RAISE(ABORT,'Subscription exhausted') END;
END;
CREATE VIEW subscription_balances AS
 SELECT s.*,s.quantity-(SELECT count(*) FROM lesson_debits d WHERE d.subscription=s.id) AS remaining
 FROM subscriptions s;
INSERT INTO schema_versions VALUES(4);
