#include "modules/media/application/cleanup_orphan_media.h"

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

#include "modules/media/domain/media_object.h"

namespace imagenote {
namespace media {
namespace {

bool HasUsableKey(const MediaObject& object) {
  return object.object_key.has_value();
}

}  // namespace

CleanupOrphanMedia::CleanupOrphanMedia(IMediaRepository& repository, IMediaStorage& storage,
                                       IClock& clock, std::chrono::seconds orphan_age,
                                       std::size_t batch_size)
    : repository_(repository),
      storage_(storage),
      clock_(clock),
      orphan_age_(orphan_age),
      batch_size_(batch_size) {
}

Result<MediaCleanupResult> CleanupOrphanMedia::Execute() const {
  if (orphan_age_.count() <= 0 || batch_size_ == 0) {
    return Result<MediaCleanupResult>::Err(
        Error{ErrorCode::kInvalidArgument, "invalid media cleanup policy", "", ""});
  }

  const auto now = clock_.Now();
  const auto cutoff = now - orphan_age_;
  MediaCleanupResult result;

  auto orphans = repository_.ListOrphanedBefore(cutoff, batch_size_);
  if (!orphans.ok()) {
    return Result<MediaCleanupResult>::Err(orphans.error());
  }
  for (const MediaObject& object : orphans.value()) {
    ++result.scanned;
    if (!HasUsableKey(object)) {
      ++result.failed;
      continue;
    }
    auto claimed = repository_.MarkDeletingIfUnreferenced(object.id, cutoff, now);
    if (!claimed.ok()) {
      return Result<MediaCleanupResult>::Err(claimed.error());
    }
    if (!claimed.value()) {
      continue;
    }
    const Status deleted_object = storage_.Delete(*object.object_key);
    if (!deleted_object.ok()) {
      ++result.failed;
      continue;
    }
    const Status deleted_row = repository_.Delete(object.id);
    if (!deleted_row.ok()) {
      ++result.failed;
      continue;
    }
    ++result.deleted;
  }

  const auto retry_delay = std::min(orphan_age_, std::chrono::seconds{3600});
  auto deleting = repository_.ListDeletingBefore(now - retry_delay, batch_size_);
  if (!deleting.ok()) {
    return Result<MediaCleanupResult>::Err(deleting.error());
  }
  for (const MediaObject& object : deleting.value()) {
    ++result.scanned;
    if (!HasUsableKey(object)) {
      ++result.failed;
      continue;
    }
    const Status deleted_object = storage_.Delete(*object.object_key);
    if (!deleted_object.ok()) {
      ++result.failed;
      continue;
    }
    const Status deleted_row = repository_.Delete(object.id);
    if (!deleted_row.ok()) {
      ++result.failed;
      continue;
    }
    ++result.deleted;
  }
  return Result<MediaCleanupResult>::Ok(result);
}

}  // namespace media
}  // namespace imagenote
