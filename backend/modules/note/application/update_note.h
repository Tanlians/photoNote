#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_UPDATE_NOTE_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_UPDATE_NOTE_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/ports/media_lookup.h"
#include "modules/note/ports/note_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct UpdateNoteRequest {
  std::optional<std::string> title;
  std::optional<std::string> content;
  std::optional<std::vector<std::uint64_t>> media_ids;
};

class UpdateNote {
 public:
  UpdateNote(INoteRepository& repository, IMediaLookup& media, IClock& clock);

  Result<NoteWithMedia> Execute(std::uint64_t note_id, std::uint64_t author_user_id,
                                const UpdateNoteRequest& request) const;

 private:
  INoteRepository& repository_;
  IMediaLookup& media_;
  IClock& clock_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_UPDATE_NOTE_H_
