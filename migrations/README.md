# ImageNote migrations

Migrations are forward-only, versioned SQL files applied by `imagenote_migrate`.

## Naming and format

- File name: `NNNN_name.up.sql` (for example `0002_identity_users.up.sql`).
- Exactly one SQL statement per file. The runner does not split SQL.
- Version numbers are unique and applied in ascending order.
- Files are immutable once applied; the runner compares SHA-256 checksums and
  refuses to run if an applied file is missing or changed.
- Files are limited to 1MB and must be regular files (no symlinks).
- SQL is trusted repository content, not user input. Do not interpolate user
  data into migrations.

## Execution semantics

- The runner creates `schema_migrations` if needed.
- It acquires a MySQL advisory lock (`GET_LOCK`) on a pinned pooled connection,
  runs pending migrations, records each version/name/checksum/execution time,
  and releases the lock.
- MySQL DDL implicitly commits. A migration is executed first, then its record
  is inserted. If the record insert fails, the schema may already have changed;
  inspect and repair manually, then rerun. Prefer idempotent (`IF NOT EXISTS`)
  migrations.
- Phase 2: `0002_identity_users.up.sql` (`users`) and
  `0003_identity_sessions.up.sql` (`user_sessions`).
- Phase 3: `0004_media_objects.up.sql` (`media_objects`).
- Phase 4: `0005_notes.up.sql` (`notes`) and `0006_note_media.up.sql` (`note_media`).
- Phase 5: `0007_comments.up.sql` (`comments`) and `0008_note_likes.up.sql` (`note_likes`).
- Phase 7: `0009_media_storage_integrity.up.sql` adds `sha256`,
  `storage_schema_version` and a 43-character object key column.

## Usage

```bash
./build/imagenote_migrate --config=config/imagenote.conf --migrations_dir=migrations --command=status
./build/imagenote_migrate --config=config/imagenote.conf --migrations_dir=migrations --command=up
```

The MySQL password is read only from `IMAGENOTE_MYSQL_PASSWORD`; never put it in
the configuration file or logs.
