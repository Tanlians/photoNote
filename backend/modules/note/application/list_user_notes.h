#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_USER_NOTES_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_USER_NOTES_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "modules/note/application/list_notes.h"
#include "modules/note/domain/note_cursor.h"
#include "modules/note/ports/note_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class ListUserNotes {
 public:
  explicit ListUserNotes(INoteRepository& repository);

  Result<NoteListResult> Execute(std::uint64_t author_user_id,
                                 const std::optional<NoteCursor>& cursor, std::size_t limit) const;

 private:
  INoteRepository& repository_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_USER_NOTES_H_
