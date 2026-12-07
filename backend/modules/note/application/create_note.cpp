#include "modules/note/application/create_note.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "modules/note/application/media_validation.h"
#include "shared/error.h"

namespace imagenote {
namespace note {

CreateNote::CreateNote(INoteRepository& repository, IMediaLookup& media, IClock& clock)
    : repository_(repository), media_(media), clock_(clock) {
}

Result<NoteWithMedia> CreateNote::Execute(const CreateNoteRequest& request) const {
  if (request.author_user_id == 0) {
    return Result<NoteWithMedia>::Err(
        Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto title = NormalizeTitle(request.title);
  if (!title.ok()) return Result<NoteWithMedia>::Err(title.error());
  const Status content = ValidateContent(request.content);
  if (!content.ok()) return Result<NoteWithMedia>::Err(content.error());
  auto media_ids = NormalizeMediaIds(request.media_ids);
  if (!media_ids.ok()) return Result<NoteWithMedia>::Err(media_ids.error());

  const Status ownership =
      internal::ValidateMediaOwnership(media_, request.author_user_id, media_ids.value());
  if (!ownership.ok()) return Result<NoteWithMedia>::Err(ownership.error());

  const auto now = clock_.Now();
  Note note;
  note.author_user_id = request.author_user_id;
  note.title = std::move(title).value();
  note.content = request.content;
  note.created_at = now;
  note.updated_at = now;

  auto id = repository_.Create(note, media_ids.value());
  if (!id.ok()) return Result<NoteWithMedia>::Err(id.error());
  note.id = id.value();

  NoteWithMedia result;
  result.note = std::move(note);
  result.media_ids = std::move(media_ids).value();
  return Result<NoteWithMedia>::Ok(std::move(result));
}

}  // namespace note
}  // namespace imagenote
