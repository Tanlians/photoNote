# Media database schema (Phase 3)

One forward-only migration: `0004_media_objects.up.sql`.

```sql
CREATE TABLE IF NOT EXISTS media_objects (
  id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  owner_user_id BIGINT UNSIGNED NOT NULL,
  object_key CHAR(34) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  mime_type VARCHAR(64) NOT NULL,
  original_filename VARCHAR(255) NOT NULL,
  size_bytes BIGINT UNSIGNED NOT NULL,
  status TINYINT UNSIGNED NOT NULL DEFAULT 1,
  created_at DATETIME(6) NOT NULL,
  updated_at DATETIME(6) NOT NULL,
  PRIMARY KEY (id),
  UNIQUE KEY uk_media_objects_object_key (object_key),
  KEY idx_media_objects_owner_created (owner_user_id, created_at, id),
  KEY idx_media_objects_status_created (status, created_at),
  CONSTRAINT fk_media_objects_owner
    FOREIGN KEY (owner_user_id) REFERENCES users (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_0900_ai_ci;
```

## Semantics

- `object_key` is the canonical 34-character key from `ObjectKey`; the client
  filename is never used as a path.
- `status`: `1` active, `2` deleting.
- `mime_type` is validated against magic bytes before insert.
- `original_filename` is display/audit data only; never concatenated into a
  path.
- `size_bytes` is the stored file size.
- `created_at`/`updated_at` are UTC.
- The URL is derived from `storage.public_base_url` and `object_key`; it is not
  stored separately.
- No row may reference a `deleting` image through `GET`.

## Cleanup

Upload writes the object before inserting metadata. If the insert fails, the
application deletes the object as compensation.

Delete marks `status=2`, removes the object, then deletes the row. If the
object deletion fails, the row remains `deleting` and is hidden from reads;
`CleanupOrphanMedia` retries it after `min(orphan_age, 1h)`. Filesystem and
MySQL do not share a transaction.

The maintenance job also claims active media older than the configured grace
period only when no `note_media` row exists. The claim is an atomic `UPDATE`
with `NOT EXISTS`, so a concurrently referenced image is skipped. See
`docs/adr/0008-background-maintenance.md`.
