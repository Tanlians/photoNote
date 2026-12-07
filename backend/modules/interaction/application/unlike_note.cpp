#include "modules/interaction/application/unlike_note.h"

#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace interaction {

UnlikeNote::UnlikeNote(ILikeRepository& repository, INoteLookup& notes)
    : repository_(repository), notes_(notes) {
}

Result<LikeResult> UnlikeNote::Execute(std::uint64_t note_id, std::uint64_t user_id) const {
  if (user_id == 0) {
    return Result<LikeResult>::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto exists = notes_.Exists(note_id);
  if (!exists.ok()) return Result<LikeResult>::Err(exists.error());
  if (!exists.value()) {
    return Result<LikeResult>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  const Status removed = repository_.Remove(user_id, note_id);
  if (!removed.ok()) return Result<LikeResult>::Err(removed.error());
  auto count = repository_.Count(note_id);
  if (!count.ok()) return Result<LikeResult>::Err(count.error());
  LikeResult result;
  result.liked = false;
  result.like_count = count.value();
  return Result<LikeResult>::Ok(result);
}

}  // namespace interaction
}  // namespace imagenote
