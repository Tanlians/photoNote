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
