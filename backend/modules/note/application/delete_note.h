#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_DELETE_NOTE_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_DELETE_NOTE_H_

#include <cstdint>

#include "modules/note/ports/note_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class DeleteNote {
 public:
  explicit DeleteNote(INoteRepository& repository);

  Status Execute(std::uint64_t note_id, std::uint64_t author_user_id) const;

 private:
  INoteRepository& repository_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_DELETE_NOTE_H_
