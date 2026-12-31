-- v0blox initial schema: accounts, sessions, audit log.
-- Written for SQLite (embedded engine). A PostgreSQL adapter is planned; see DECISIONS.md.

CREATE TABLE users (
  id              INTEGER PRIMARY KEY AUTOINCREMENT,
  username        TEXT    NOT NULL,
  username_lower  TEXT    NOT NULL UNIQUE,
  email           TEXT    NOT NULL,
  email_lower     TEXT    NOT NULL UNIQUE,
  display_name    TEXT    NOT NULL,
  bio             TEXT    NOT NULL DEFAULT '',
  avatar_color    TEXT    NOT NULL DEFAULT '#6366F1',
  password_hash   TEXT    NOT NULL,
  role            TEXT    NOT NULL DEFAULT 'member' CHECK (role IN ('member', 'creator', 'moderator', 'admin')),
  status          TEXT    NOT NULL DEFAULT 'active' CHECK (status IN ('active', 'restricted', 'banned')),
  created_at      TEXT    NOT NULL,
  updated_at      TEXT    NOT NULL
);

CREATE TABLE sessions (
  id            INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id       INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  token_hash    TEXT    NOT NULL UNIQUE,
  created_at    TEXT    NOT NULL,
  expires_at    TEXT    NOT NULL,
  last_seen_at  TEXT    NOT NULL,
  ip            TEXT    NOT NULL DEFAULT '',
  user_agent    TEXT    NOT NULL DEFAULT ''
);

CREATE INDEX idx_sessions_user_id ON sessions(user_id);
CREATE INDEX idx_sessions_expires_at ON sessions(expires_at);

CREATE TABLE audit_log (
  id             INTEGER PRIMARY KEY AUTOINCREMENT,
  actor_user_id  INTEGER REFERENCES users(id) ON DELETE SET NULL,
  action         TEXT    NOT NULL,
  target         TEXT    NOT NULL DEFAULT '',
  ip             TEXT    NOT NULL DEFAULT '',
  metadata       TEXT    NOT NULL DEFAULT '{}',
  created_at     TEXT    NOT NULL
);

CREATE INDEX idx_audit_log_actor ON audit_log(actor_user_id);
CREATE INDEX idx_audit_log_action ON audit_log(action);
