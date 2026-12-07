# Note database schema (Phase 4)

Two forward-only migrations:

| Version | File | Purpose |
|---|---|---|
| 0005 | `0005_notes.up.sql` | `notes` |
| 0006 | `0006_note_media.up.sql` | `note_media` |

## notes

```sql
CREATE TABLE IF NOT EXISTS notes (
  id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  author_user_id BIGINT UNSIGNED NOT NULL,
  title VARCHAR(120) NOT NULL,
  content TEXT NOT NULL,
  created_at DATETIME(6) NOT NULL,
  updated_at DATETIME(6) NOT NULL,
  PRIMARY KEY (id),
  KEY idx_notes_created (created_at, id),
  KEY idx_notes_author_created (author_user_id, created_at, id),
  CONSTRAINT fk_notes_author
    FOREIGN KEY (author_user_id) REFERENCES users (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

- `created_at`/`updated_at` are UTC.
- List indexes match `ORDER BY created_at DESC, id DESC` and the user list.

## note_media

```sql
CREATE TABLE IF NOT EXISTS note_media (
  note_id BIGINT UNSIGNED NOT NULL,
  media_id BIGINT UNSIGNED NOT NULL,
  sort_order INT UNSIGNED NOT NULL,
  PRIMARY KEY (note_id, media_id),
  UNIQUE KEY uk_note_media_order (note_id, sort_order),
  KEY idx_note_media_media (media_id),
  CONSTRAINT fk_note_media_note
    FOREIGN KEY (note_id) REFERENCES notes (id) ON DELETE CASCADE,
  CONSTRAINT fk_note_media_media
    FOREIGN KEY (media_id) REFERENCES media_objects (id) ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

- `sort_order` is the client-provided position (0-based).
- A media object cannot be deleted while referenced; the Media module checks this
  before touching storage/metadata.
- Deleting a note cascades `note_media`; the Media object is retained.
- Create/update note and note_media in one transaction.

## Cursor

The API cursor is `"<unix_seconds>:<id>"`. Repository SQL uses:

```text
created_at < cursor_time OR (created_at = cursor_time AND id < cursor_id)
ORDER BY created_at DESC, id DESC LIMIT ?
```

No `OFFSET` pagination is used.
