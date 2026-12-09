#include "modules/note/application/list_rankings.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

Error InvalidLimit() {
  return Error{ErrorCode::kInvalidArgument, "limit must be 1-50", "", ""};
}

Error InvalidCursor() {
  return Error{ErrorCode::kInvalidArgument, "ranking cursor does not match sort", "", ""};
}

}  // namespace

ListRankings::ListRankings(INoteRepository& repository) : repository_(repository) {
}

Result<RankingListResult> ListRankings::Execute(const ListRankingsRequest& request) const {
  if (request.limit == 0 || request.limit > 50) {
    return Result<RankingListResult>::Err(InvalidLimit());
  }
  if (request.cursor.has_value() && request.cursor->sort != request.sort) {
    return Result<RankingListResult>::Err(InvalidCursor());
  }

  auto page = repository_.ListRanked(request.sort, request.cursor, request.limit);
  if (!page.ok()) return Result<RankingListResult>::Err(page.error());

  RankingPage page_value = std::move(page).value();
  RankingListResult result;
  result.notes = std::move(page_value.notes);
  if (page_value.has_more && !result.notes.empty()) {
    const RankedNote& last = result.notes.back();
    RankingCursor next;
    next.sort = request.sort;
    next.score = request.sort == RankingSort::kLikes ? last.like_count : last.note.note.view_count;
    next.created_at = last.note.note.created_at;
    next.id = last.note.note.id;
    result.next_cursor = EncodeRankingCursor(next);
  }
  return Result<RankingListResult>::Ok(std::move(result));
}

}  // namespace note
}  // namespace imagenote
