#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_CREATE_NOTE_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_CREATE_NOTE_H_

#include <cstdint>
#include <string>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/ports/media_lookup.h"
#include "modules/note/ports/note_repository.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct CreateNoteRequest {
  std::uint64_t author_user_id = 0;
  std::string title;
  std::string content;
  std::vector<std::uint64_t> media_ids;
};

class CreateNote {
 public:
  CreateNote(INoteRepository& repository, IMediaLookup& media, IClock& clock);

  Result<NoteWithMedia> Execute(const CreateNoteRequest& request) const;

 private:
  INoteRepository& repository_;
  IMediaLookup& media_;
  IClock& clock_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_CREATE_NOTE_H_
