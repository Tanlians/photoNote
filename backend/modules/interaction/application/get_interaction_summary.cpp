#include "modules/interaction/application/get_interaction_summary.h"

#include <cstdint>

#include "shared/error.h"

namespace imagenote {
namespace interaction {

GetInteractionSummary::GetInteractionSummary(ICommentRepository& comments, ILikeRepository& likes,
                                             INoteLookup& notes)
    : comments_(comments), likes_(likes), notes_(notes) {
}

Result<InteractionSummary> GetInteractionSummary::Execute(std::uint64_t note_id) const {
  auto exists = notes_.Exists(note_id);
  if (!exists.ok()) return Result<InteractionSummary>::Err(exists.error());
  if (!exists.value()) {
    return Result<InteractionSummary>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  auto like_count = likes_.Count(note_id);
  if (!like_count.ok()) return Result<InteractionSummary>::Err(like_count.error());
  auto comment_count = comments_.Count(note_id);
  if (!comment_count.ok()) return Result<InteractionSummary>::Err(comment_count.error());
  InteractionSummary summary;
  summary.like_count = like_count.value();
  summary.comment_count = comment_count.value();
  return Result<InteractionSummary>::Ok(summary);
}

}  // namespace interaction
}  // namespace imagenote
