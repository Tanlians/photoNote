#ifndef IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MYSQL_NOTE_REPOSITORY_H_
#define IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MYSQL_NOTE_REPOSITORY_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/domain/note_cursor.h"
#include "modules/note/domain/ranking_cursor.h"
#include "modules/note/ports/note_repository.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class MySqlNoteRepository final : public INoteRepository {
 public:
  explicit MySqlNoteRepository(IMySqlClient& client);

  Result<std::uint64_t> Create(const Note& note,
                               const std::vector<std::uint64_t>& media_ids) override;
  Result<std::optional<NoteWithMedia>> FindById(std::uint64_t note_id) override;
  Status Update(const Note& note, const std::vector<std::uint64_t>& media_ids,
                std::chrono::system_clock::time_point updated_at) override;
  Status Delete(std::uint64_t note_id) override;
  Status IncrementViewCount(std::uint64_t note_id) override;
  Result<NotePage> ListLatest(const std::optional<NoteCursor>& cursor, std::size_t limit) override;
  Result<NotePage> ListByUser(std::uint64_t author_user_id, const std::optional<NoteCursor>& cursor,
                              std::size_t limit) override;
  Result<RankingPage> ListRanked(RankingSort sort, const std::optional<RankingCursor>& cursor,
                                 std::size_t limit) override;

 private:
  Result<std::vector<std::uint64_t>> LoadMediaIds(std::uint64_t note_id);
  Result<std::map<std::uint64_t, std::vector<std::uint64_t>>> LoadMediaIdsForNotes(
      const std::vector<std::uint64_t>& note_ids);
  Result<NotePage> ListWithAuthor(std::optional<std::uint64_t> author_user_id,
                                  const std::optional<NoteCursor>& cursor, std::size_t limit);

  IMySqlClient& client_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MYSQL_NOTE_REPOSITORY_H_
