#include "modules/interaction/infrastructure/mysql_like_repository.h"

#include <cstdint>
#include <string>

#include "modules/interaction/infrastructure/mysql_mapping.h"
#include "platform/mysql/mysql_types.h"
#include "shared/error.h"

namespace imagenote {
namespace interaction {
namespace {
Error CountError(std::string detail) {
  return Error{ErrorCode::kInternal, "like count failed", std::move(detail), ""};
}
}  // namespace

MySqlLikeRepository::MySqlLikeRepository(IMySqlClient& client) : client_(client) {
}

Status MySqlLikeRepository::Add(std::uint64_t user_id, std::uint64_t note_id,
                                std::chrono::system_clock::time_point created_at) {
  auto result = client_.Execute(
      "INSERT INTO note_likes (user_id, note_id, created_at) VALUES (?, ?, ?) "
      "ON DUPLICATE KEY UPDATE user_id = user_id",
      {MySqlParam(user_id), MySqlParam(note_id), MySqlParam(internal::FormatUtc(created_at))});
  if (!result.ok()) return Status::Err(result.error());
  return Status::Ok();
}

Status MySqlLikeRepository::Remove(std::uint64_t user_id, std::uint64_t note_id) {
  auto result = client_.Execute("DELETE FROM note_likes WHERE user_id = ? AND note_id = ?",
                                {MySqlParam(user_id), MySqlParam(note_id)});
  if (!result.ok()) return Status::Err(result.error());
  return Status::Ok();
}

Result<bool> MySqlLikeRepository::IsLiked(std::uint64_t user_id, std::uint64_t note_id) {
  auto result =
      client_.Execute("SELECT COUNT(*) AS count FROM note_likes WHERE user_id = ? AND note_id = ?",
                      {MySqlParam(user_id), MySqlParam(note_id)});
  if (!result.ok()) return Result<bool>::Err(result.error());
  if (result.value().rows.empty() || result.value().rows[0].fields.empty()) {
    return Result<bool>::Err(CountError("missing like state"));
  }
  try {
    return Result<bool>::Ok(std::stoull(result.value().rows[0].fields[0].value) > 0);
  } catch (...) {
    return Result<bool>::Err(CountError("invalid like state"));
  }
}

Result<std::uint64_t> MySqlLikeRepository::Count(std::uint64_t note_id) {
  auto result = client_.Execute("SELECT COUNT(*) AS count FROM note_likes WHERE note_id = ?",
                                {MySqlParam(note_id)});
  if (!result.ok()) return Result<std::uint64_t>::Err(result.error());
  if (result.value().rows.empty() || result.value().rows[0].fields.empty()) {
    return Result<std::uint64_t>::Err(CountError("missing count"));
  }
  try {
    return Result<std::uint64_t>::Ok(std::stoull(result.value().rows[0].fields[0].value));
  } catch (...) {
    return Result<std::uint64_t>::Err(CountError("invalid count"));
  }
}

}  // namespace interaction
}  // namespace imagenote
