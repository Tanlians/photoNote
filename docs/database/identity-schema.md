# Identity database schema (Phase 2)

Phase 2 adds two forward-only migrations. The migration runner executes exactly
one SQL statement per file, so indexes and constraints are part of each
`CREATE TABLE` statement.

| Version | File | Purpose |
|---|---|---|
| 0002 | `0002_identity_users.up.sql` | `users` |
| 0003 | `0003_identity_sessions.up.sql` | `user_sessions` |

## users

```sql
CREATE TABLE IF NOT EXISTS users (
  id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  username VARCHAR(32) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin NOT NULL,
  password_hash VARCHAR(255) NOT NULL,
  display_name VARCHAR(64) NOT NULL,
  bio VARCHAR(500) NOT NULL DEFAULT '',
  status TINYINT UNSIGNED NOT NULL DEFAULT 1,
  created_at DATETIME(6) NOT NULL,
  updated_at DATETIME(6) NOT NULL,
  PRIMARY KEY (id),
  UNIQUE KEY uk_users_username (username)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

- `username` is stored lowercase and uses a binary collation so uniqueness is
  exact after application normalization.
- `status`: `1` active, `2` disabled. Phase 2 only creates active users.
- `password_hash` stores the self-describing PBKDF2 string; never plaintext.
- `created_at`/`updated_at` are UTC `DATETIME(6)`, written by the application.

## user_sessions

```sql
CREATE TABLE IF NOT EXISTS user_sessions (
  id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  user_id BIGINT UNSIGNED NOT NULL,
  token_hash CHAR(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  created_at DATETIME(6) NOT NULL,
  expires_at DATETIME(6) NOT NULL,
  revoked_at DATETIME(6) NULL,
  PRIMARY KEY (id),
  UNIQUE KEY uk_user_sessions_token_hash (token_hash),
  KEY idx_user_sessions_user_id (user_id),
  KEY idx_user_sessions_expires_at (expires_at),
  CONSTRAINT fk_user_sessions_user
    FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

- `token_hash` is SHA-256 lowercase hex (64 ASCII bytes); the plaintext token is
  never stored.
- One row per login; multiple active sessions per user are allowed.
- `expires_at` is checked by the application; expired rows may be deleted lazily.
- `revoked_at` is set by logout; revoked sessions are rejected.

## Query/index expectations

- Login/lookup by username uses `uk_users_username`.
- Session validation uses `uk_user_sessions_token_hash` and filters
  `revoked_at IS NULL AND expires_at > now`.
- User session cleanup can scan `idx_user_sessions_expires_at`.
- Profile updates use the primary key.
- All repository SQL uses bound parameters through `IMySqlClient::Execute`; no
  user input is concatenated.
