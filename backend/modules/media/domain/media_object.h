#ifndef IMAGENOTE_MODULES_MEDIA_DOMAIN_MEDIA_OBJECT_H_
#define IMAGENOTE_MODULES_MEDIA_DOMAIN_MEDIA_OBJECT_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

#include "shared/types/object_key.h"

namespace imagenote {
namespace media {

enum class MediaStatus : std::uint8_t {
  kActive = 1,
  kDeleting = 2,
};

struct MediaObject {
  std::uint64_t id = 0;
  std::uint64_t owner_user_id = 0;
  std::optional<ObjectKey> object_key;
  std::string mime_type;
  std::string original_filename;
  std::uint64_t size_bytes = 0;
  // Lowercase SHA-256 of the stored bytes. Empty for rows created before the
  // Phase 7 integrity migration; backfill with scripts/media_integrity_check.py.
  std::string sha256;
  // 1 = extensionless legacy keys, 2 = key with image extension.
  std::uint32_t storage_schema_version = 1;
  MediaStatus status = MediaStatus::kActive;
  std::chrono::system_clock::time_point created_at{};
  std::chrono::system_clock::time_point updated_at{};
};

struct MediaView {
  std::uint64_t id = 0;
  std::string url;
  std::string mime_type;
  std::uint64_t size_bytes = 0;
  std::chrono::system_clock::time_point created_at{};
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_DOMAIN_MEDIA_OBJECT_H_
