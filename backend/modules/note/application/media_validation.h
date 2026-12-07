#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_MEDIA_VALIDATION_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_MEDIA_VALIDATION_H_

#include <cstdint>
#include <string>
#include <vector>

#include "modules/note/ports/media_lookup.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace note {
namespace internal {

inline Status ValidateMediaOwnership(IMediaLookup& lookup, std::uint64_t author_user_id,
                                     const std::vector<std::uint64_t>& media_ids) {
  for (const std::uint64_t media_id : media_ids) {
    auto media = lookup.Find(media_id);
    if (!media.ok()) {
      return Status::Err(media.error());
    }
    if (!media.value().has_value() || !media.value()->active) {
      return Status::Err(Error{ErrorCode::kInvalidArgument, "invalid media", "", ""});
    }
    if (media.value()->owner_user_id != author_user_id) {
      return Status::Err(Error{ErrorCode::kPermissionDenied, "media not owned by author", "", ""});
    }
  }
  return Status::Ok();
}

}  // namespace internal
}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_MEDIA_VALIDATION_H_
