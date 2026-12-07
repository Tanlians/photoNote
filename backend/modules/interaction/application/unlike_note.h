#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_UNLIKE_NOTE_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_UNLIKE_NOTE_H_

#include <cstdint>

#include "modules/interaction/application/like_note.h"
#include "modules/interaction/ports/like_repository.h"
#include "modules/interaction/ports/note_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class UnlikeNote {
 public:
  UnlikeNote(ILikeRepository& repository, INoteLookup& notes);

  Result<LikeResult> Execute(std::uint64_t note_id, std::uint64_t user_id) const;

 private:
  ILikeRepository& repository_;
  INoteLookup& notes_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_UNLIKE_NOTE_H_
