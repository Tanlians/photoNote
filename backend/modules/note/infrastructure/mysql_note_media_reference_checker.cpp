#include "modules/note/infrastructure/mysql_note_media_reference_checker.h"

#include <cstdint>
#include <string>

#include "platform/mysql/mysql_types.h"
#include "shared/error.h"

namespace imagenote {
namespace note {

MySqlNoteMediaReferenceChecker::MySqlNoteMediaReferenceChecker(IMySqlClient& client)
    : client_(client) {
}

Result<bool> MySqlNoteMediaReferenceChecker::IsReferenced(std::uint64_t media_id) {
  auto result = client_.Execute("SELECT COUNT(*) AS count FROM note_media WHERE media_id = ?",
                                {MySqlParam(media_id)});
  if (!result.ok()) return Result<bool>::Err(result.error());
  if (result.value().rows.empty() || result.value().rows[0].fields.empty()) {
    return Result<bool>::Err(
        Error{ErrorCode::kInternal, "reference check failed", "missing count", ""});
  }
  try {
    return Result<bool>::Ok(std::stoull(result.value().rows[0].fields[0].value) > 0);
  } catch (...) {
    return Result<bool>::Err(
        Error{ErrorCode::kInternal, "reference check failed", "invalid count", ""});
  }
}

}  // namespace note
}  // namespace imagenote
