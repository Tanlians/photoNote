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
