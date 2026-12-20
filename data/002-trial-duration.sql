-- Existing trial rows retain the historical duration of 60 minutes.
-- New trials explicitly store 30; the migration never rewrites past appointments.
ALTER TABLE trial_lessons ADD COLUMN duration_minutes INTEGER NOT NULL DEFAULT 60 CHECK(duration_minutes IN (30,60));
CREATE INDEX IF NOT EXISTS applications_tutor_day ON applications(tutor,day,hour);
INSERT INTO schema_versions VALUES(2);
