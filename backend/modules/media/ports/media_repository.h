#ifndef IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REPOSITORY_H_
#define IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "modules/media/domain/media_object.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class IMediaRepository {
 public:
  virtual ~IMediaRepository() = default;

  virtual Result<std::uint64_t> Create(const MediaObject& object) = 0;
  virtual Result<std::optional<MediaObject>> FindById(std::uint64_t id) = 0;
  virtual Status MarkDeleting(std::uint64_t id,
                              std::chrono::system_clock::time_point updated_at) = 0;

  // Maintenance queries. Active orphans are older than created_before and have
  // no note_media row. Deleting rows are retried after updated_before. Both
  // results are bounded by limit.
  virtual Result<std::vector<MediaObject>> ListOrphanedBefore(
      std::chrono::system_clock::time_point created_before, std::size_t limit) = 0;
  virtual Result<std::vector<MediaObject>> ListDeletingBefore(
      std::chrono::system_clock::time_point updated_before, std::size_t limit) = 0;

  // Atomically claims an old unreferenced active row for deletion. Returns
  // false when the row was referenced or changed concurrently.
  virtual Result<bool> MarkDeletingIfUnreferenced(
      std::uint64_t id, std::chrono::system_clock::time_point created_before,
      std::chrono::system_clock::time_point updated_at) = 0;

  virtual Status Delete(std::uint64_t id) = 0;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REPOSITORY_H_
