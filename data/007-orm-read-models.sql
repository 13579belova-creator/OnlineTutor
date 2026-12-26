-- Read-only relational projections mapped through SQLite ORM.
-- Existing tables, records, indexes and triggers remain unchanged.
-- These tables previously were created on each startup in C++.
CREATE TABLE IF NOT EXISTS student_tutor_links(
 student INTEGER NOT NULL REFERENCES users(id),
 tutor INTEGER NOT NULL REFERENCES tutor_subjects(tutor),
 PRIMARY KEY(student,tutor)
);
CREATE TABLE IF NOT EXISTS retired_tutors(tutor INTEGER PRIMARY KEY REFERENCES tutor_subjects(tutor));
CREATE TABLE IF NOT EXISTS retired_subjects(subject INTEGER PRIMARY KEY REFERENCES subjects(id));
CREATE VIEW IF NOT EXISTS orm_subjects AS
 SELECT s.id,s.title,coalesce(v.hidden,0) AS hidden,
        EXISTS(SELECT 1 FROM retired_subjects r WHERE r.subject=s.id) AS retired,
        (SELECT count(*) FROM tutor_subject_links l WHERE l.subject=s.id
          AND NOT EXISTS(SELECT 1 FROM tutor_visibility h WHERE h.tutor=l.tutor AND h.hidden=1)) AS tutor_count
 FROM subjects s LEFT JOIN subject_visibility v ON v.subject=s.id;
CREATE VIEW IF NOT EXISTS orm_catalog AS
 SELECT c.*,coalesce(v.hidden,0) AS hidden,
        EXISTS(SELECT 1 FROM retired_tutors r WHERE r.tutor=c.tutor) AS retired
 FROM catalog c LEFT JOIN tutor_visibility v ON v.tutor=c.tutor;
CREATE VIEW IF NOT EXISTS orm_subject_links AS
 SELECT l.tutor,l.subject,s.title,u.name AS tutor_name,
        coalesce(sv.hidden,0) AS subject_hidden,coalesce(tv.hidden,0) AS tutor_hidden
 FROM tutor_subject_links l JOIN subjects s ON s.id=l.subject JOIN users u ON u.id=l.tutor
 LEFT JOIN subject_visibility sv ON sv.subject=l.subject
 LEFT JOIN tutor_visibility tv ON tv.tutor=l.tutor;
CREATE VIEW IF NOT EXISTS orm_students AS
 SELECT u.id,u.name,coalesce(c.phone,'') AS phone
 FROM users u LEFT JOIN credentials c ON c.user=u.id WHERE u.role='student';
CREATE VIEW IF NOT EXISTS orm_student_links AS
 SELECT l.student,l.tutor,u.name AS student_name,t.name AS tutor_name
 FROM student_tutor_links l JOIN users u ON u.id=l.student JOIN users t ON t.id=l.tutor;
CREATE VIEW IF NOT EXISTS orm_credits AS
 SELECT p.id,p.student,p.tutor,p.kind,p.quantity,p.amount,p.left_count,
        u.name AS student_name,t.name AS tutor_name
 FROM credits p JOIN users u ON u.id=p.student JOIN users t ON t.id=p.tutor;
CREATE VIEW IF NOT EXISTS orm_packages AS
 SELECT b.id,b.student,b.tutor,b.format,b.quantity,b.discount,b.base_rub,b.amount_kopecks,
        b.remaining,b.subject_id,s.title,u.name AS student_name,t.name AS tutor_name
 FROM subscription_balances b JOIN users u ON u.id=b.student JOIN users t ON t.id=b.tutor
 JOIN subjects s ON s.id=b.subject_id;
CREATE VIEW IF NOT EXISTS orm_lessons AS
 SELECT l.id,l.student,l.tutor,l.format,l.group_key,l.day,l.hour,l.duration_minutes,l.status,
        l.cancel_at,l.note,EXISTS(SELECT 1 FROM lesson_debits d WHERE d.lesson=l.id) AS charged,
        coalesce(m.name,'') AS marker,s.title,u.name AS student_name,t.name AS tutor_name
 FROM lessons l JOIN users u ON u.id=l.student JOIN users t ON t.id=l.tutor
 LEFT JOIN users m ON m.id=l.marked_by JOIN subjects s ON s.id=l.subject_id;
CREATE VIEW IF NOT EXISTS orm_trials AS
 SELECT t.id,t.student,t.tutor,t.day,t.hour,t.status,t.duration_minutes,
        l.name AS lead_name,l.goal,c.name AS tutor_name,s.title
 FROM trial_lessons t JOIN leads l ON l.id=t.lead JOIN catalog c ON c.tutor=t.tutor
 JOIN subjects s ON s.id=t.subject_id;
CREATE VIEW IF NOT EXISTS orm_leads AS
 SELECT l.id,l.name,l.phone,l.goal,coalesce(c.name,'') AS tutor_name,
        coalesce(s.title,'') AS title,coalesce(l.requested_day,'') AS requested_day,
        coalesce(l.requested_hour,'') AS requested_hour,l.status,l.subject_id
 FROM leads l LEFT JOIN catalog c ON c.tutor=l.tutor LEFT JOIN subjects s ON s.id=l.subject_id;
CREATE VIEW IF NOT EXISTS orm_free_slots AS
 SELECT a.id,a.tutor,a.day,a.hour FROM availability a
 WHERE NOT EXISTS(SELECT 1 FROM tutor_visibility v WHERE v.tutor=a.tutor AND v.hidden=1)
 AND EXISTS(SELECT 1 FROM tutor_subject_links l WHERE l.tutor=a.tutor
            AND NOT EXISTS(SELECT 1 FROM subject_visibility sv WHERE sv.subject=l.subject AND sv.hidden=1))
 AND NOT EXISTS(SELECT 1 FROM applications p WHERE p.tutor=a.tutor AND p.day=a.day
   AND p.status<>'cancelled'
   AND cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER)
       < cast(substr(p.hour,1,2) AS INTEGER)*60+cast(substr(p.hour,4,2) AS INTEGER)+60
   AND cast(substr(p.hour,1,2) AS INTEGER)*60+cast(substr(p.hour,4,2) AS INTEGER)
       < cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER)+30)
 AND NOT EXISTS(SELECT 1 FROM trial_lessons t WHERE t.tutor=a.tutor AND t.day=a.day
   AND t.status<>'cancelled'
   AND cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER)
       < cast(substr(t.hour,1,2) AS INTEGER)*60+cast(substr(t.hour,4,2) AS INTEGER)+t.duration_minutes
   AND cast(substr(t.hour,1,2) AS INTEGER)*60+cast(substr(t.hour,4,2) AS INTEGER)
       < cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER)+30)
 AND NOT EXISTS(SELECT 1 FROM lessons l WHERE l.tutor=a.tutor AND l.day=a.day
   AND l.status<>'cancelled'
   AND cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER)
       < cast(substr(l.hour,1,2) AS INTEGER)*60+cast(substr(l.hour,4,2) AS INTEGER)+l.duration_minutes
   AND cast(substr(l.hour,1,2) AS INTEGER)*60+cast(substr(l.hour,4,2) AS INTEGER)
       < cast(substr(a.hour,1,2) AS INTEGER)*60+cast(substr(a.hour,4,2) AS INTEGER)+30);
CREATE VIEW IF NOT EXISTS orm_weekly_work AS
 SELECT date(l.day,'weekday 0','-6 days') AS monday,u.id,u.name,
 count(DISTINCT CASE WHEN l.status='completed' THEN
   l.day||'|'||l.hour||'|'||l.format||'|'||l.group_key||'|'||l.subject_id END) AS sessions,
 sum(CASE WHEN l.status='completed' THEN 1 ELSE 0 END) AS completed,
 sum(CASE WHEN d.lesson IS NOT NULL THEN 1 ELSE 0 END) AS charged,
 sum(CASE WHEN l.status='cancelled' AND d.lesson IS NOT NULL THEN 1 ELSE 0 END) AS cancelled,
 sum(CASE WHEN l.status IN ('scheduled','cancel_requested') THEN 1 ELSE 0 END) AS pending
 FROM lessons l JOIN users u ON u.id=l.tutor LEFT JOIN lesson_debits d ON d.lesson=l.id
 GROUP BY date(l.day,'weekday 0','-6 days'),u.id,u.name;
INSERT INTO schema_versions VALUES(7);
