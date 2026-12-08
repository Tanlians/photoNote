#include "modules/identity/infrastructure/mysql_session_repository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "modules/identity/infrastructure/mysql_mapping.h"
#include "platform/mysql/mysql_types.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error MappingError(std::string detail) {
  return Error{ErrorCode::kInternal, "session mapping failed", std::move(detail), ""};
}

Result<UserSession> SessionFromRow(const MySqlRow& row) {
  auto id = internal::UInt64Field(row, "id");
  if (!id.ok()) return Result<UserSession>::Err(id.error());
  auto user_id = internal::UInt64Field(row, "user_id");
  if (!user_id.ok()) return Result<UserSession>::Err(user_id.error());
  auto token_hash = internal::StringField(row, "token_hash");
  if (!token_hash.ok()) return Result<UserSession>::Err(token_hash.error());
  auto created_at = internal::TimeField(row, "created_at");
  if (!created_at.ok()) return Result<UserSession>::Err(created_at.error());
  auto expires_at = internal::TimeField(row, "expires_at");
  if (!expires_at.ok()) return Result<UserSession>::Err(expires_at.error());
  auto revoked_at = internal::OptionalTimeField(row, "revoked_at");
  if (!revoked_at.ok()) return Result<UserSession>::Err(revoked_at.error());

  UserSession session;
  session.id = id.value();
  session.user_id = user_id.value();
  session.token_hash = std::move(token_hash).value();
  session.created_at = created_at.value();
  session.expires_at = expires_at.value();
  session.revoked_at = revoked_at.value();
  return Result<UserSession>::Ok(std::move(session));
}

}  // namespace

MySqlSessionRepository::MySqlSessionRepository(IMySqlClient& client) : client_(client) {
}

Result<std::uint64_t> MySqlSessionRepository::Create(const UserSession& session) {
  const std::string sql =
      "INSERT INTO user_sessions (user_id, token_hash, created_at, expires_at) "
      "VALUES (?, ?, ?, ?)";
  auto result = client_.Execute(sql, {MySqlParam(session.user_id), MySqlParam(session.token_hash),
                                      MySqlParam(internal::FormatUtc(session.created_at)),
                                      MySqlParam(internal::FormatUtc(session.expires_at))});
  if (!result.ok()) {
    return Result<std::uint64_t>::Err(result.error());
  }
  if (result.value().last_insert_id == 0) {
    return Result<std::uint64_t>::Err(MappingError("insert did not return an id"));
  }
  return Result<std::uint64_t>::Ok(result.value().last_insert_id);
}

Result<std::optional<UserSession>> MySqlSessionRepository::FindByTokenHash(
    std::string_view token_hash) {
  const std::string sql =
      "SELECT id, user_id, token_hash, created_at, expires_at, revoked_at "
      "FROM user_sessions WHERE token_hash = ? LIMIT 1";
  auto result = client_.Execute(sql, {MySqlParam(std::string(token_hash))});
  if (!result.ok()) {
    return Result<std::optional<UserSession>>::Err(result.error());
  }
  if (result.value().rows.empty()) {
    return Result<std::optional<UserSession>>::Ok(std::nullopt);
  }
  auto session = SessionFromRow(result.value().rows.front());
  if (!session.ok()) {
    return Result<std::optional<UserSession>>::Err(session.error());
  }
  return Result<std::optional<UserSession>>::Ok(std::move(session).value());
}

Status MySqlSessionRepository::Revoke(std::uint64_t session_id,
                                      std::chrono::system_clock::time_point revoked_at) {
  const std::string sql =
      "UPDATE user_sessions SET revoked_at = ? WHERE id = ? AND revoked_at IS NULL";
  auto result =
      client_.Execute(sql, {MySqlParam(internal::FormatUtc(revoked_at)), MySqlParam(session_id)});
  if (!result.ok()) {
    return Status::Err(result.error());
  }
  return Status::Ok();
}

Result<std::uint64_t> MySqlSessionRepository::DeleteExpired(
    std::chrono::system_clock::time_point now) {
  const std::string sql = "DELETE FROM user_sessions WHERE expires_at <= ?";
  auto result = client_.Execute(sql, {MySqlParam(internal::FormatUtc(now))});
  if (!result.ok()) {
    return Result<std::uint64_t>::Err(result.error());
  }
  return Result<std::uint64_t>::Ok(result.value().affected_rows);
}

}  // namespace identity
}  // namespace imagenote
