# Interaction database schema (Phase 5)

Two forward-only migrations:

| Version | File | Purpose |
|---|---|---|
| 0007 | `0007_comments.up.sql` | `comments` |
| 0008 | `0008_note_likes.up.sql` | `note_likes` |

## comments

```sql
CREATE TABLE IF NOT EXISTS comments (
  id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  note_id BIGINT UNSIGNED NOT NULL,
  author_user_id BIGINT UNSIGNED NOT NULL,
  content VARCHAR(1000) NOT NULL,
  created_at DATETIME(6) NOT NULL,
  PRIMARY KEY (id),
  KEY idx_comments_note_created (note_id, created_at, id),
  CONSTRAINT fk_comments_note
    FOREIGN KEY (note_id) REFERENCES notes (id) ON DELETE CASCADE,
  CONSTRAINT fk_comments_author
    FOREIGN KEY (author_user_id) REFERENCES users (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

## note_likes

```sql
CREATE TABLE IF NOT EXISTS note_likes (
  user_id BIGINT UNSIGNED NOT NULL,
  note_id BIGINT UNSIGNED NOT NULL,
  created_at DATETIME(6) NOT NULL,
  PRIMARY KEY (user_id, note_id),
  KEY idx_note_likes_note_created (note_id, created_at),
  CONSTRAINT fk_note_likes_user
    FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE,
  CONSTRAINT fk_note_likes_note
    FOREIGN KEY (note_id) REFERENCES notes (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

- The primary key makes likes unique and idempotent.
- Deleting a note cascades comments and likes.
- Like counts are `COUNT(*)` queries in Phase 5; no Redis authority.
- Comment text is stored as plain text and never rendered as HTML by the
  server.
