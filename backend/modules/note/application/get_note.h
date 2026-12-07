#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_GET_NOTE_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_GET_NOTE_H_

#include <cstdint>

#include "modules/note/domain/note.h"
#include "modules/note/ports/note_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class GetNote {
 public:
  explicit GetNote(INoteRepository& repository);

  Result<NoteWithMedia> Execute(std::uint64_t note_id) const;

 private:
  INoteRepository& repository_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_GET_NOTE_H_
