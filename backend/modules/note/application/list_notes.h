#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_NOTES_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_NOTES_H_

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/domain/note_cursor.h"
#include "modules/note/ports/note_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct NoteListResult {
  std::vector<NoteWithMedia> notes;
  std::optional<std::string> next_cursor;
};

class ListNotes {
 public:
  explicit ListNotes(INoteRepository& repository);

  Result<NoteListResult> Execute(const std::optional<NoteCursor>& cursor, std::size_t limit) const;

 private:
  INoteRepository& repository_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_NOTES_H_
