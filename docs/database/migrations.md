# Database migrations

## Bookkeeping table

Phase 1 creates only:

```sql
CREATE TABLE IF NOT EXISTS schema_migrations (
  version BIGINT UNSIGNED NOT NULL,
  name VARCHAR(191) NOT NULL,
  checksum CHAR(64) NOT NULL,
  applied_at TIMESTAMP(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6),
  execution_ms INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (version),
  UNIQUE KEY uk_schema_migrations_name (name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

Phase 2 adds `users` and `user_sessions`; Phase 3 adds `media_objects`;
Phase 4 adds `notes` and `note_media`; Phase 5 adds `comments` and
`note_likes`; Phase 7 adds media checksum/storage-version columns in
`0009_media_storage_integrity.up.sql`; Phase 8 adds `notes.view_count` and its
views index in `0010_note_view_count.up.sql`. Never edit an already-applied
migration.

## Files

- Pattern: `NNNN_name.up.sql` (`^([0-9]{4})_([a-z0-9_]+)\.up\.sql$`).
- Exactly one SQL statement per file; no SQL splitting.
- Unique version and unique name; sorted by version.
- Immutable after apply: SHA-256 checksum is compared; a missing or changed
  applied file blocks `up`.
- Maximum 1MB; symlinks/non-regular files are rejected.
- SQL is trusted repository content. Never interpolate request data.

## Execution

- `imagenote_migrate up` creates `schema_migrations`, acquires a MySQL advisory
  lock (`GET_LOCK`) on a pinned pooled transaction, verifies checksums, applies
  pending files in order and inserts their records.
- The lock session is a pooled `MysqlTransaction` socket; brpc MySQL does not
  support `connection_type=single`. Migration SQL and record inserts use the
  normal pooled client. Do not execute DDL on the transaction socket.
- MySQL DDL implicitly commits. The SQL runs first, then the record is inserted.
  If record insertion fails, inspect the schema and repair/re-run; migrations
  should be idempotent (`IF NOT EXISTS` where appropriate).
- `status` reports applied/pending and checksum inconsistencies without applying.

## CLI

```bash
./build/backend/tools/imagenote_migrate \
  --config=config/imagenote.conf \
  --migrations_dir=migrations \
  --command=status
```

Set `IMAGENOTE_MYSQL_PASSWORD` in the environment; never put the password in the
configuration file or logs.

## Phase plan

- Phase 2: `users`, `user_sessions`.
- Phase 3: `media_objects`.
- Phase 4: `notes`, `note_media`.
- Phase 5: `comments`, `note_likes`; favorites later.
- Phase 7: `media_objects.sha256`, `storage_schema_version`, extension-capable
  `object_key`; legacy keys are migrated with
  `scripts/media_storage_tool.py migrate-keys --apply`.
- Phase 8: `notes.view_count` plus `idx_notes_view_count`; no separate ranking
  table. The view counter is incremented by the Note detail use case.

Each phase adds new immutable migration files; do not edit applied ones.
