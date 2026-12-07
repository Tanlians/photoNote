#include "modules/media/application/delete_image.h"

#include <cstdint>

#include "modules/media/domain/media_object.h"
#include "shared/error.h"

namespace imagenote {
namespace media {
namespace {

Error NotFound() {
  return Error{ErrorCode::kNotFound, "image not found", "", ""};
}

Error Forbidden() {
  return Error{ErrorCode::kPermissionDenied, "forbidden", "", ""};
}

}  // namespace

DeleteImage::DeleteImage(IMediaRepository& repository, IMediaStorage& storage,
                         IMediaReferenceChecker& reference_checker, IClock& clock)
    : repository_(repository),
      storage_(storage),
      reference_checker_(reference_checker),
      clock_(clock) {
}

Status DeleteImage::Execute(std::uint64_t media_id, std::uint64_t owner_user_id) const {
  if (media_id == 0 || owner_user_id == 0) {
    return Status::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto found = repository_.FindById(media_id);
  if (!found.ok()) {
    return Status::Err(found.error());
  }
  if (!found.value().has_value() || found.value()->status != MediaStatus::kActive ||
      !found.value()->object_key.has_value()) {
    return Status::Err(NotFound());
  }
  const MediaObject& object = *found.value();
  if (object.owner_user_id != owner_user_id) {
    return Status::Err(Forbidden());
  }
  auto referenced = reference_checker_.IsReferenced(media_id);
  if (!referenced.ok()) {
    return Status::Err(referenced.error());
  }
  if (referenced.value()) {
    return Status::Err(Error{ErrorCode::kConflict, "media is referenced", "", ""});
  }

  const auto now = clock_.Now();
  const Status marked = repository_.MarkDeleting(media_id, now);
  if (!marked.ok()) {
    return marked;
  }
  const Status deleted = storage_.Delete(*object.object_key);
  if (!deleted.ok()) {
    // The row stays in deleting state and is hidden from GET. A later cleanup
    // job can retry without exposing a broken active object.
    return deleted;
  }
  return repository_.Delete(media_id);
}

}  // namespace media
}  // namespace imagenote
