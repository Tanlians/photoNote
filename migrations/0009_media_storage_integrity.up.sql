ALTER TABLE media_objects
  MODIFY COLUMN object_key VARCHAR(43) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  ADD COLUMN sha256 CHAR(64) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
  ADD COLUMN storage_schema_version INT UNSIGNED NOT NULL DEFAULT 1,
  ADD KEY idx_media_objects_sha256 (sha256);
