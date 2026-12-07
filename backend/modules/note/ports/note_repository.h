#ifndef IMAGENOTE_MODULES_NOTE_PORTS_NOTE_REPOSITORY_H_
#define IMAGENOTE_MODULES_NOTE_PORTS_NOTE_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/domain/note_cursor.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct NotePage {
  std::vector<NoteWithMedia> notes;
  bool has_more = false;
};

class INoteRepository {
 public:
  virtual ~INoteRepository() = default;

  virtual Result<std::uint64_t> Create(const Note& note,
                                       const std::vector<std::uint64_t>& media_ids) = 0;
  virtual Result<std::optional<NoteWithMedia>> FindById(std::uint64_t note_id) = 0;
  virtual Status Update(const Note& note, const std::vector<std::uint64_t>& media_ids,
                        std::chrono::system_clock::time_point updated_at) = 0;
  virtual Status Delete(std::uint64_t note_id) = 0;

  virtual Result<NotePage> ListLatest(const std::optional<NoteCursor>& cursor,
                                      std::size_t limit) = 0;
  virtual Result<NotePage> ListByUser(std::uint64_t author_user_id,
                                      const std::optional<NoteCursor>& cursor,
                                      std::size_t limit) = 0;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_PORTS_NOTE_REPOSITORY_H_
