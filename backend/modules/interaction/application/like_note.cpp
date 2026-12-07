#include "modules/interaction/application/like_note.h"

#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace interaction {

LikeNote::LikeNote(ILikeRepository& repository, INoteLookup& notes, IClock& clock)
    : repository_(repository), notes_(notes), clock_(clock) {
}

Result<LikeResult> LikeNote::Execute(std::uint64_t note_id, std::uint64_t user_id) const {
  if (user_id == 0) {
    return Result<LikeResult>::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto exists = notes_.Exists(note_id);
  if (!exists.ok()) return Result<LikeResult>::Err(exists.error());
  if (!exists.value()) {
    return Result<LikeResult>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  const Status added = repository_.Add(user_id, note_id, clock_.Now());
  if (!added.ok()) return Result<LikeResult>::Err(added.error());
  auto count = repository_.Count(note_id);
  if (!count.ok()) return Result<LikeResult>::Err(count.error());
  LikeResult result;
  result.liked = true;
  result.like_count = count.value();
  return Result<LikeResult>::Ok(result);
}

}  // namespace interaction
}  // namespace imagenote
