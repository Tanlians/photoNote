# ADR 0011: Media object keys, checksums and storage version

- Status: Accepted (2026-12-08)
- Context: The media module already stored metadata in MySQL and bytes in
  `LocalFileStorage`, following Discourse/Mastodon/Immich/PhotoPrism's general
  separation. Phase 7 exposed two correctness gaps: extensionless object keys
  made Nginx/Vite return `application/octet-stream`, and there was no content
  checksum or storage-layout version for integrity checks or future migrations.
- Scope: metadata format and local object keys. S3/MinIO, thumbnails and
  direct-to-object-storage uploads remain later work.

## Decisions

1. **Object key extension**: `ObjectKey` accepts an optional lowercase
   alphanumeric extension (`34–43` characters total). New uploads use the
   detected image format's extension (`jpg/png/gif/webp`), so static servers can
   infer the correct MIME type from the path.
2. **Legacy compatibility**: extensionless 34-character keys remain parseable.
   `scripts/media_storage_tool.py migrate-keys` copies a legacy file to the new
   key, updates the row, then removes the old file. Dry-run is the default;
   `--apply` is explicit and should follow a backup.
3. **Content checksum**: `media_objects.sha256` stores the lowercase SHA-256 of
   the uploaded bytes. New uploads always populate it. A backfill command
   computes it for pre-existing files.
4. **Storage schema version**: `storage_schema_version` is `1` for legacy
   extensionless keys and `2` for extension-bearing keys. This mirrors the
   storage-layout versioning used by Mastodon/Discourse and gives future
   migrations a discriminator.
5. **Integrity tool**: `scripts/media_storage_tool.py check` compares MySQL rows
   with files under `storage.root`, reporting missing files, untracked files,
   size/SHA-256 mismatches, missing checksums and legacy keys. It reports only;
   it never deletes data.
6. **No content deduplication yet**: SHA-256 is stored and indexed for future
   deduplication, but uploads still create independent rows/files. Per-owner
   deduplication and reference counting would complicate deletion semantics and
   are deferred.
7. **No new database binary storage**: bytes remain outside MySQL. The checksum
   is metadata, not a replacement for object storage.
8. **Static-server readability**: uploaded object files are created `0644` and
   directories `0755`; the `.tmp` staging directory remains `0700`. Existing
   objects must be adjusted with `find ... -type f -exec chmod 0644` when moving
   to a different Nginx worker user.

## References

- Discourse tracks uploads in an `uploads` table with SHA1/metadata while
  `FileStore` handles local/S3 storage and reference cleanup.
- Mastodon keeps `media_attachments` metadata in PostgreSQL and files in
  Paperclip-backed local/S3/Swift/Azure storage, with storage layout versions.
- Immich stores asset checksums/checksum algorithms and runs database-vs-disk
  integrity checks.
- PhotoPrism indexes originals and sidecars rather than storing media blobs in
  the database.

## Consequences

- New image URLs carry an extension and return a correct `Content-Type`.
- Existing objects are migrated explicitly; until then, the integrity tool
  reports legacy keys.
- The checksum index can support future duplicate detection without making
  deduplication mandatory.
- The two-system consistency issue remains: upload writes the file before the
  row, deletes mark `status=2`, and the cleanup job retries. The integrity tool
  detects drift but does not auto-repair it.
- The migration is not idempotent at the SQL level (MySQL lacks `ADD COLUMN IF
  NOT EXISTS`); integration tests use a dedicated migration table name so they
  cannot drop the shared `schema_migrations` table.
