CREATE TABLE subject_visibility(
 subject INTEGER PRIMARY KEY REFERENCES subjects(id),
 hidden INTEGER NOT NULL DEFAULT 0 CHECK(hidden IN (0,1))
);
CREATE TABLE tutor_subject_links(
 tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 subject INTEGER NOT NULL REFERENCES subjects(id),
 PRIMARY KEY(tutor,subject)
);
INSERT INTO tutor_subject_links SELECT tutor,subject FROM tutor_subjects;
INSERT INTO subject_visibility(subject,hidden)
 SELECT id,1 FROM subjects WHERE title IN ('Астрономия','ИЗО','Музыка');

-- Historical records keep their subject when tutor assignments change.
ALTER TABLE leads ADD COLUMN subject_id INTEGER REFERENCES subjects(id);
ALTER TABLE trial_lessons ADD COLUMN subject_id INTEGER REFERENCES subjects(id);
ALTER TABLE lessons ADD COLUMN subject_id INTEGER REFERENCES subjects(id);
ALTER TABLE subscriptions ADD COLUMN subject_id INTEGER REFERENCES subjects(id);
UPDATE leads SET subject_id=(SELECT subject FROM tutor_subjects WHERE tutor=leads.tutor);
UPDATE trial_lessons SET subject_id=(SELECT subject FROM tutor_subjects WHERE tutor=trial_lessons.tutor);
UPDATE lessons SET subject_id=(SELECT subject FROM tutor_subjects WHERE tutor=lessons.tutor);
UPDATE subscriptions SET subject_id=(SELECT subject FROM tutor_subjects WHERE tutor=subscriptions.tutor);

DROP TRIGGER debit_scope;
CREATE TRIGGER debit_scope BEFORE INSERT ON lesson_debits BEGIN
 SELECT CASE WHEN NOT EXISTS(
   SELECT 1 FROM lessons l JOIN subscriptions s ON s.id=NEW.subscription
   WHERE l.id=NEW.lesson AND l.student=s.student AND l.tutor=s.tutor AND l.format=s.format AND l.subject_id=s.subject_id
 ) THEN RAISE(ABORT,'Subscription scope mismatch') END;
 SELECT CASE WHEN (SELECT count(*) FROM lesson_debits WHERE subscription=NEW.subscription)>=
 (SELECT quantity FROM subscriptions WHERE id=NEW.subscription)
 THEN RAISE(ABORT,'Subscription exhausted') END;
END;
DROP VIEW subscription_balances;
CREATE VIEW subscription_balances AS
 SELECT s.*,s.quantity-(SELECT count(*) FROM lesson_debits d WHERE d.subscription=s.id) AS remaining
 FROM subscriptions s;
INSERT INTO schema_versions VALUES(5);
