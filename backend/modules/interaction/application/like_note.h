#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_LIKE_NOTE_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_LIKE_NOTE_H_

#include <cstdint>

#include "modules/interaction/ports/like_repository.h"
#include "modules/interaction/ports/note_lookup.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

struct LikeResult {
  bool liked = false;
  std::uint64_t like_count = 0;
};

class LikeNote {
 public:
  LikeNote(ILikeRepository& repository, INoteLookup& notes, IClock& clock);

  Result<LikeResult> Execute(std::uint64_t note_id, std::uint64_t user_id) const;

 private:
  ILikeRepository& repository_;
  INoteLookup& notes_;
  IClock& clock_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_LIKE_NOTE_H_
