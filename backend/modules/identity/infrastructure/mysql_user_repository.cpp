#include "modules/identity/infrastructure/mysql_user_repository.h"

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

constexpr char kSelectColumns[] =
    "id, username, password_hash, display_name, bio, status, created_at, updated_at";

Error MappingError(std::string detail) {
  return Error{ErrorCode::kInternal, "user mapping failed", std::move(detail), ""};
}

Result<User> UserFromRow(const MySqlRow& row) {
  auto id = internal::UInt64Field(row, "id");
  if (!id.ok()) return Result<User>::Err(id.error());
  auto username = internal::StringField(row, "username");
  if (!username.ok()) return Result<User>::Err(username.error());
  auto password_hash = internal::StringField(row, "password_hash");
  if (!password_hash.ok()) return Result<User>::Err(password_hash.error());
  auto display_name = internal::StringField(row, "display_name");
  if (!display_name.ok()) return Result<User>::Err(display_name.error());
  auto bio = internal::StringField(row, "bio");
  if (!bio.ok()) return Result<User>::Err(bio.error());
  auto status = internal::UInt64Field(row, "status");
  if (!status.ok()) return Result<User>::Err(status.error());
  auto created_at = internal::TimeField(row, "created_at");
  if (!created_at.ok()) return Result<User>::Err(created_at.error());
  auto updated_at = internal::TimeField(row, "updated_at");
  if (!updated_at.ok()) return Result<User>::Err(updated_at.error());

  User user;
  user.id = id.value();
  user.username = std::move(username).value();
  user.password_hash = std::move(password_hash).value();
  auto profile = MakeProfile(display_name.value(), bio.value());
  if (!profile.ok()) {
    return Result<User>::Err(MappingError(profile.error().detail));
  }
  user.profile = std::move(profile).value();
  if (status.value() == static_cast<std::uint64_t>(UserStatus::kActive)) {
    user.status = UserStatus::kActive;
  } else if (status.value() == static_cast<std::uint64_t>(UserStatus::kDisabled)) {
    user.status = UserStatus::kDisabled;
  } else {
    return Result<User>::Err(MappingError("unknown user status"));
  }
  user.created_at = created_at.value();
  user.updated_at = updated_at.value();
  return Result<User>::Ok(std::move(user));
}

}  // namespace

MySqlUserRepository::MySqlUserRepository(IMySqlClient& client) : client_(client) {
}

Result<std::uint64_t> MySqlUserRepository::Create(const User& user) {
  const std::string sql =
      "INSERT INTO users (username, password_hash, display_name, bio, status, created_at, "
      "updated_at) VALUES (?, ?, ?, ?, ?, ?, ?)";
  std::vector<MySqlParam> params{
      user.username,
      user.password_hash,
      user.profile.display_name,
      user.profile.bio,
      static_cast<std::int64_t>(user.status),
      internal::FormatUtc(user.created_at),
      internal::FormatUtc(user.updated_at),
  };
  auto result = client_.Execute(sql, params);
  if (!result.ok()) {
    return Result<std::uint64_t>::Err(result.error());
  }
  if (result.value().last_insert_id == 0) {
    return Result<std::uint64_t>::Err(MappingError("insert did not return an id"));
  }
  return Result<std::uint64_t>::Ok(result.value().last_insert_id);
}

Result<std::optional<User>> MySqlUserRepository::FindByUsername(std::string_view username) {
  const std::string sql =
      std::string("SELECT ") + kSelectColumns + " FROM users WHERE username = ? LIMIT 1";
  auto result = client_.Execute(sql, {MySqlParam(std::string(username))});
  if (!result.ok()) {
    return Result<std::optional<User>>::Err(result.error());
  }
  if (result.value().rows.empty()) {
    return Result<std::optional<User>>::Ok(std::nullopt);
  }
  auto user = UserFromRow(result.value().rows.front());
  if (!user.ok()) {
    return Result<std::optional<User>>::Err(user.error());
  }
  return Result<std::optional<User>>::Ok(std::move(user).value());
}

Result<std::optional<User>> MySqlUserRepository::FindById(std::uint64_t user_id) {
  const std::string sql =
      std::string("SELECT ") + kSelectColumns + " FROM users WHERE id = ? LIMIT 1";
  auto result = client_.Execute(sql, {MySqlParam(user_id)});
  if (!result.ok()) {
    return Result<std::optional<User>>::Err(result.error());
  }
  if (result.value().rows.empty()) {
    return Result<std::optional<User>>::Ok(std::nullopt);
  }
  auto user = UserFromRow(result.value().rows.front());
  if (!user.ok()) {
    return Result<std::optional<User>>::Err(user.error());
  }
  return Result<std::optional<User>>::Ok(std::move(user).value());
}

Status MySqlUserRepository::UpdateProfile(std::uint64_t user_id, const Profile& profile,
                                          std::chrono::system_clock::time_point updated_at) {
  const std::string sql = "UPDATE users SET display_name = ?, bio = ?, updated_at = ? WHERE id = ?";
  auto result =
      client_.Execute(sql, {MySqlParam(profile.display_name), MySqlParam(profile.bio),
                            MySqlParam(internal::FormatUtc(updated_at)), MySqlParam(user_id)});
  if (!result.ok()) {
    return Status::Err(result.error());
  }
  return Status::Ok();
}

}  // namespace identity
}  // namespace imagenote
