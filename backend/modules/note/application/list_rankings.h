#ifndef IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_RANKINGS_H_
#define IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_RANKINGS_H_

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/domain/ranking_cursor.h"
#include "modules/note/ports/note_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct ListRankingsRequest {
  RankingSort sort = RankingSort::kLikes;
  std::optional<RankingCursor> cursor;
  std::size_t limit = 10;
};

struct RankingListResult {
  std::vector<RankedNote> notes;
  std::optional<std::string> next_cursor;
};

class ListRankings {
 public:
  explicit ListRankings(INoteRepository& repository);

  Result<RankingListResult> Execute(const ListRankingsRequest& request) const;

 private:
  INoteRepository& repository_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_APPLICATION_LIST_RANKINGS_H_
