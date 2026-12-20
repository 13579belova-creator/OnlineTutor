-- Additive migration: the previous tables and their history remain intact.
BEGIN IMMEDIATE;
CREATE TABLE IF NOT EXISTS schema_versions(version INTEGER PRIMARY KEY);
CREATE TABLE IF NOT EXISTS tutor_visibility(
 tutor INTEGER PRIMARY KEY REFERENCES tutor_subjects(tutor),
 hidden INTEGER NOT NULL DEFAULT 0 CHECK(hidden IN (0,1))
);
CREATE TABLE IF NOT EXISTS availability(
 id INTEGER PRIMARY KEY,
 tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 day TEXT NOT NULL, hour TEXT NOT NULL,
 UNIQUE(tutor,day,hour)
);
CREATE TABLE IF NOT EXISTS leads(
 id INTEGER PRIMARY KEY,
 name TEXT NOT NULL, phone TEXT NOT NULL, goal TEXT NOT NULL,
 tutor INTEGER REFERENCES tutor_subjects(tutor),
 slot INTEGER REFERENCES availability(id) ON DELETE SET NULL,
 requested_day TEXT, requested_hour TEXT,
 status TEXT NOT NULL DEFAULT 'new' CHECK(status IN ('new','contacted','confirmed','rejected')),
 created TEXT NOT NULL DEFAULT (datetime('now')),
 CHECK((requested_day IS NULL) = (requested_hour IS NULL))
);
CREATE INDEX IF NOT EXISTS leads_status ON leads(status,id);
CREATE TABLE IF NOT EXISTS trial_lessons(
 id INTEGER PRIMARY KEY,
 lead INTEGER NOT NULL UNIQUE REFERENCES leads(id),
 tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 student INTEGER REFERENCES users(id),
 day TEXT NOT NULL, hour TEXT NOT NULL,
 status TEXT NOT NULL DEFAULT 'scheduled' CHECK(status IN ('scheduled','completed','cancelled')),
 attendance TEXT CHECK(attendance IN ('present','absent')),
 CHECK((status='completed') = (attendance IS NOT NULL))
);
CREATE UNIQUE INDEX IF NOT EXISTS trial_tutor_slot ON trial_lessons(tutor,day,hour) WHERE status<>'cancelled';
CREATE UNIQUE INDEX IF NOT EXISTS trial_student_slot ON trial_lessons(student,day,hour) WHERE status<>'cancelled';
INSERT OR IGNORE INTO schema_versions VALUES(1);
COMMIT;
