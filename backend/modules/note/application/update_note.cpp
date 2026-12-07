#include "modules/note/application/update_note.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "modules/note/application/media_validation.h"
#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {
Error NotFound() {
  return Error{ErrorCode::kNotFound, "note not found", "", ""};
}
Error Forbidden() {
  return Error{ErrorCode::kPermissionDenied, "forbidden", "", ""};
}
}  // namespace

UpdateNote::UpdateNote(INoteRepository& repository, IMediaLookup& media, IClock& clock)
    : repository_(repository), media_(media), clock_(clock) {
}

Result<NoteWithMedia> UpdateNote::Execute(std::uint64_t note_id, std::uint64_t author_user_id,
                                          const UpdateNoteRequest& request) const {
  if (note_id == 0 || author_user_id == 0) {
    return Result<NoteWithMedia>::Err(
        Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  if (!request.title.has_value() && !request.content.has_value() &&
      !request.media_ids.has_value()) {
    return Result<NoteWithMedia>::Err(
        Error{ErrorCode::kInvalidArgument, "invalid note", "no fields to update", ""});
  }

  auto found = repository_.FindById(note_id);
  if (!found.ok()) return Result<NoteWithMedia>::Err(found.error());
  if (!found.value().has_value()) return Result<NoteWithMedia>::Err(NotFound());
  NoteWithMedia current = std::move(found).value().value();
  if (current.note.author_user_id != author_user_id) {
    return Result<NoteWithMedia>::Err(Forbidden());
  }

  std::string title = current.note.title;
  if (request.title.has_value()) {
    auto normalized = NormalizeTitle(*request.title);
    if (!normalized.ok()) return Result<NoteWithMedia>::Err(normalized.error());
    title = std::move(normalized).value();
  }
  std::string content = current.note.content;
  if (request.content.has_value()) {
    const Status valid = ValidateContent(*request.content);
    if (!valid.ok()) return Result<NoteWithMedia>::Err(valid.error());
    content = *request.content;
  }

  std::vector<std::uint64_t> media_ids = current.media_ids;
  if (request.media_ids.has_value()) {
    auto normalized = NormalizeMediaIds(*request.media_ids);
    if (!normalized.ok()) return Result<NoteWithMedia>::Err(normalized.error());
    media_ids = std::move(normalized).value();
    const Status ownership = internal::ValidateMediaOwnership(media_, author_user_id, media_ids);
    if (!ownership.ok()) return Result<NoteWithMedia>::Err(ownership.error());
  }

  const auto now = clock_.Now();
  Note updated = current.note;
  updated.title = std::move(title);
  updated.content = std::move(content);
  updated.updated_at = now;

  const Status status = repository_.Update(updated, media_ids, now);
  if (!status.ok()) return Result<NoteWithMedia>::Err(status.error());

  NoteWithMedia result;
  result.note = std::move(updated);
  result.media_ids = std::move(media_ids);
  return Result<NoteWithMedia>::Ok(std::move(result));
}

}  // namespace note
}  // namespace imagenote
