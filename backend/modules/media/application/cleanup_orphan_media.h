#ifndef IMAGENOTE_MODULES_MEDIA_APPLICATION_CLEANUP_ORPHAN_MEDIA_H_
#define IMAGENOTE_MODULES_MEDIA_APPLICATION_CLEANUP_ORPHAN_MEDIA_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "modules/media/ports/media_repository.h"
#include "modules/media/ports/media_storage.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

struct MediaCleanupResult {
  std::uint64_t scanned = 0;
  std::uint64_t deleted = 0;
  std::uint64_t failed = 0;
};

class CleanupOrphanMedia {
 public:
  CleanupOrphanMedia(IMediaRepository& repository, IMediaStorage& storage, IClock& clock,
                     std::chrono::seconds orphan_age, std::size_t batch_size);

  // Deletes active media that has no note_media reference and is older than
  // orphan_age, then retries rows left in the deleting state after a storage
  // or metadata failure.
  Result<MediaCleanupResult> Execute() const;

 private:
  IMediaRepository& repository_;
  IMediaStorage& storage_;
  IClock& clock_;
  std::chrono::seconds orphan_age_;
  std::size_t batch_size_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_APPLICATION_CLEANUP_ORPHAN_MEDIA_H_
