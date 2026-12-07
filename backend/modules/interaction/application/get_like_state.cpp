#include "modules/interaction/application/get_like_state.h"

#include <cstdint>

#include "shared/error.h"

namespace imagenote {
namespace interaction {

GetLikeState::GetLikeState(ILikeRepository& likes, INoteLookup& notes)
    : likes_(likes), notes_(notes) {
}

Result<LikeState> GetLikeState::Execute(std::uint64_t note_id, std::uint64_t user_id) const {
  if (user_id == 0) {
    return Result<LikeState>::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto exists = notes_.Exists(note_id);
  if (!exists.ok()) return Result<LikeState>::Err(exists.error());
  if (!exists.value()) {
    return Result<LikeState>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  auto liked = likes_.IsLiked(user_id, note_id);
  if (!liked.ok()) return Result<LikeState>::Err(liked.error());
  auto count = likes_.Count(note_id);
  if (!count.ok()) return Result<LikeState>::Err(count.error());
  LikeState state;
  state.liked = liked.value();
  state.like_count = count.value();
  return Result<LikeState>::Ok(state);
}

}  // namespace interaction
}  // namespace imagenote
