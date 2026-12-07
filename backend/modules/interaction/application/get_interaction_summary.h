#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_GET_INTERACTION_SUMMARY_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_GET_INTERACTION_SUMMARY_H_

#include <cstdint>

#include "modules/interaction/ports/comment_repository.h"
#include "modules/interaction/ports/like_repository.h"
#include "modules/interaction/ports/note_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

struct InteractionSummary {
  std::uint64_t like_count = 0;
  std::uint64_t comment_count = 0;
};

class GetInteractionSummary {
 public:
  GetInteractionSummary(ICommentRepository& comments, ILikeRepository& likes, INoteLookup& notes);

  Result<InteractionSummary> Execute(std::uint64_t note_id) const;

 private:
  ICommentRepository& comments_;
  ILikeRepository& likes_;
  INoteLookup& notes_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_GET_INTERACTION_SUMMARY_H_
