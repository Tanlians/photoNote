#include "modules/note/application/list_user_notes.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {
Error InvalidLimit() {
  return Error{ErrorCode::kInvalidArgument, "invalid limit", "limit must be 1-50", ""};
}
Error InvalidUser() {
  return Error{ErrorCode::kInvalidArgument, "invalid user id", "", ""};
}
}  // namespace

ListUserNotes::ListUserNotes(INoteRepository& repository) : repository_(repository) {
}

Result<NoteListResult> ListUserNotes::Execute(std::uint64_t author_user_id,
                                              const std::optional<NoteCursor>& cursor,
                                              std::size_t limit) const {
  if (author_user_id == 0) return Result<NoteListResult>::Err(InvalidUser());
  if (limit == 0 || limit > 50) return Result<NoteListResult>::Err(InvalidLimit());

  auto page = repository_.ListByUser(author_user_id, cursor, limit);
  if (!page.ok()) return Result<NoteListResult>::Err(page.error());

  NotePage page_value = std::move(page).value();
  NoteListResult result;
  result.notes = std::move(page_value.notes);
  if (page_value.has_more && !result.notes.empty()) {
    const Note& last = result.notes.back().note;
    NoteCursor next;
    next.created_at = last.created_at;
    next.id = last.id;
    result.next_cursor = EncodeNoteCursor(next);
  }
  return Result<NoteListResult>::Ok(std::move(result));
}

}  // namespace note
}  // namespace imagenote
