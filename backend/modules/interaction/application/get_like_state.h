#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_GET_LIKE_STATE_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_GET_LIKE_STATE_H_

#include <cstdint>

#include "modules/interaction/ports/like_repository.h"
#include "modules/interaction/ports/note_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

struct LikeState {
  bool liked = false;
  std::uint64_t like_count = 0;
};

class GetLikeState {
 public:
  GetLikeState(ILikeRepository& likes, INoteLookup& notes);

  Result<LikeState> Execute(std::uint64_t note_id, std::uint64_t user_id) const;

 private:
  ILikeRepository& likes_;
  INoteLookup& notes_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_GET_LIKE_STATE_H_
