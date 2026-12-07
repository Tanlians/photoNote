#include "modules/note/application/get_note_reference.h"

#include <cstdint>
#include <optional>
#include <utility>

namespace imagenote {
namespace note {

GetNoteReference::GetNoteReference(INoteRepository& repository) : repository_(repository) {
}

Result<std::optional<NoteReference>> GetNoteReference::Execute(std::uint64_t note_id) const {
  auto found = repository_.FindById(note_id);
  if (!found.ok()) {
    return Result<std::optional<NoteReference>>::Err(found.error());
  }
  if (!found.value().has_value()) {
    return Result<std::optional<NoteReference>>::Ok(std::nullopt);
  }
  NoteReference reference;
  reference.id = found.value()->note.id;
  reference.author_user_id = found.value()->note.author_user_id;
  return Result<std::optional<NoteReference>>::Ok(std::move(reference));
}

}  // namespace note
}  // namespace imagenote
