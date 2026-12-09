ALTER TABLE notes
  ADD COLUMN view_count BIGINT UNSIGNED NOT NULL DEFAULT 0,
  ADD KEY idx_notes_view_count (view_count, created_at, id);
