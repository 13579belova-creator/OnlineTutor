CREATE TABLE credentials(
 user INTEGER PRIMARY KEY REFERENCES users(id),
 phone TEXT NOT NULL UNIQUE,
 salt TEXT NOT NULL,
 password_hash TEXT NOT NULL,
 iterations INTEGER NOT NULL CHECK(iterations>=600000)
);
CREATE TABLE sessions(
 token_hash TEXT PRIMARY KEY,
 user INTEGER NOT NULL REFERENCES credentials(user),
 expires INTEGER NOT NULL
);
CREATE INDEX sessions_expiry ON sessions(expires);
INSERT INTO schema_versions VALUES(3);
