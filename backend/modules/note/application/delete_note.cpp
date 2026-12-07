#include "modules/note/application/delete_note.h"

#include <cstdint>

#include "shared/error.h"

namespace imagenote {
namespace note {

DeleteNote::DeleteNote(INoteRepository& repository) : repository_(repository) {
}

Status DeleteNote::Execute(std::uint64_t note_id, std::uint64_t author_user_id) const {
  if (note_id == 0 || author_user_id == 0) {
    return Status::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto found = repository_.FindById(note_id);
  if (!found.ok()) return Status::Err(found.error());
  if (!found.value().has_value()) {
    return Status::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  if (found.value()->note.author_user_id != author_user_id) {
    return Status::Err(Error{ErrorCode::kPermissionDenied, "forbidden", "", ""});
  }
  return repository_.Delete(note_id);
}

}  // namespace note
}  // namespace imagenote
