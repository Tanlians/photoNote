#include "modules/note/application/get_note.h"

#include <cstdint>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace note {

GetNote::GetNote(INoteRepository& repository) : repository_(repository) {
}

Result<NoteWithMedia> GetNote::Execute(std::uint64_t note_id) const {
  if (note_id == 0) {
    return Result<NoteWithMedia>::Err(
        Error{ErrorCode::kInvalidArgument, "invalid note id", "", ""});
  }
  auto found = repository_.FindById(note_id);
  if (!found.ok()) return Result<NoteWithMedia>::Err(found.error());
  if (!found.value().has_value()) {
    return Result<NoteWithMedia>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  return Result<NoteWithMedia>::Ok(std::move(found).value().value());
}

}  // namespace note
}  // namespace imagenote
