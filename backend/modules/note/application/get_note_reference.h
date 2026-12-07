#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_GET_NOTE_REFERENCE_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_GET_NOTE_REFERENCE_H_

#include <cstdint>
#include <optional>

#include "modules/note/ports/note_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct NoteReference {
  std::uint64_t id = 0;
  std::uint64_t author_user_id = 0;
};

class GetNoteReference {
 public:
  explicit GetNoteReference(INoteRepository& repository);

  Result<std::optional<NoteReference>> Execute(std::uint64_t note_id) const;

 private:
  INoteRepository& repository_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_GET_NOTE_REFERENCE_H_
