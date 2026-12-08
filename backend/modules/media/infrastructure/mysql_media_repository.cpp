#include "modules/media/infrastructure/mysql_media_repository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "modules/media/infrastructure/mysql_mapping.h"
#include "platform/mysql/mysql_types.h"
#include "shared/error.h"
#include "shared/types/object_key.h"

namespace imagenote {
namespace media {
namespace {

constexpr char kSelectColumns[] =
    "id, owner_user_id, object_key, mime_type, original_filename, size_bytes, sha256, "
    "storage_schema_version, status, created_at, updated_at";

constexpr char kSelectColumnsAliased[] =
    "m.id AS id, m.owner_user_id AS owner_user_id, m.object_key AS object_key, "
    "m.mime_type AS mime_type, m.original_filename AS original_filename, "
    "m.size_bytes AS size_bytes, m.sha256 AS sha256, "
    "m.storage_schema_version AS storage_schema_version, m.status AS status, "
    "m.created_at AS created_at, m.updated_at AS updated_at";

Error MappingError(std::string detail) {
  return Error{ErrorCode::kInternal, "media mapping failed", std::move(detail), ""};
}

Result<MediaObject> MediaFromRow(const MySqlRow& row) {
  auto id = internal::UInt64Field(row, "id");
  if (!id.ok()) return Result<MediaObject>::Err(id.error());
  auto owner = internal::UInt64Field(row, "owner_user_id");
  if (!owner.ok()) return Result<MediaObject>::Err(owner.error());
  auto key_text = internal::StringField(row, "object_key");
  if (!key_text.ok()) return Result<MediaObject>::Err(key_text.error());
  auto key = ObjectKey::Parse(key_text.value());
  if (!key.ok()) return Result<MediaObject>::Err(MappingError(key.error().detail));
  auto mime = internal::StringField(row, "mime_type");
  if (!mime.ok()) return Result<MediaObject>::Err(mime.error());
  auto filename = internal::StringField(row, "original_filename");
  if (!filename.ok()) return Result<MediaObject>::Err(filename.error());
  auto size = internal::UInt64Field(row, "size_bytes");
  if (!size.ok()) return Result<MediaObject>::Err(size.error());
  auto sha256 = internal::StringField(row, "sha256");
  if (!sha256.ok()) return Result<MediaObject>::Err(sha256.error());
  auto schema_version = internal::UInt64Field(row, "storage_schema_version");
  if (!schema_version.ok()) return Result<MediaObject>::Err(schema_version.error());
  auto status = internal::UInt64Field(row, "status");
  if (!status.ok()) return Result<MediaObject>::Err(status.error());
  auto created = internal::TimeField(row, "created_at");
  if (!created.ok()) return Result<MediaObject>::Err(created.error());
  auto updated = internal::TimeField(row, "updated_at");
  if (!updated.ok()) return Result<MediaObject>::Err(updated.error());

  MediaObject object;
  object.id = id.value();
  object.owner_user_id = owner.value();
  object.object_key = key.value();
  object.mime_type = std::move(mime).value();
  object.original_filename = std::move(filename).value();
  object.size_bytes = size.value();
  object.sha256 = std::move(sha256).value();
  if (schema_version.value() > UINT32_MAX) {
    return Result<MediaObject>::Err(MappingError("storage schema version out of range"));
  }
  object.storage_schema_version = static_cast<std::uint32_t>(schema_version.value());
  if (status.value() == static_cast<std::uint64_t>(MediaStatus::kActive)) {
    object.status = MediaStatus::kActive;
  } else if (status.value() == static_cast<std::uint64_t>(MediaStatus::kDeleting)) {
    object.status = MediaStatus::kDeleting;
  } else {
    return Result<MediaObject>::Err(MappingError("unknown media status"));
  }
  object.created_at = created.value();
  object.updated_at = updated.value();
  return Result<MediaObject>::Ok(std::move(object));
}

}  // namespace

MySqlMediaRepository::MySqlMediaRepository(IMySqlClient& client) : client_(client) {
}

Result<std::uint64_t> MySqlMediaRepository::Create(const MediaObject& object) {
  if (!object.object_key.has_value()) {
    return Result<std::uint64_t>::Err(MappingError("missing object key"));
  }
  const std::string sql =
      "INSERT INTO media_objects (owner_user_id, object_key, mime_type, original_filename, "
      "size_bytes, sha256, storage_schema_version, status, created_at, updated_at) "
      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
  auto result = client_.Execute(
      sql, {MySqlParam(object.owner_user_id), MySqlParam(object.object_key->value()),
            MySqlParam(object.mime_type), MySqlParam(object.original_filename),
            MySqlParam(object.size_bytes), MySqlParam(object.sha256),
            MySqlParam(static_cast<std::uint64_t>(object.storage_schema_version)),
            MySqlParam(static_cast<std::int64_t>(object.status)),
            MySqlParam(internal::FormatUtc(object.created_at)),
            MySqlParam(internal::FormatUtc(object.updated_at))});
  if (!result.ok()) {
    return Result<std::uint64_t>::Err(result.error());
  }
  if (result.value().last_insert_id == 0) {
    return Result<std::uint64_t>::Err(MappingError("insert did not return an id"));
  }
  return Result<std::uint64_t>::Ok(result.value().last_insert_id);
}

Result<std::optional<MediaObject>> MySqlMediaRepository::FindById(std::uint64_t id) {
  const std::string sql =
      std::string("SELECT ") + kSelectColumns + " FROM media_objects WHERE id = ? LIMIT 1";
  auto result = client_.Execute(sql, {MySqlParam(id)});
  if (!result.ok()) {
    return Result<std::optional<MediaObject>>::Err(result.error());
  }
  if (result.value().rows.empty()) {
    return Result<std::optional<MediaObject>>::Ok(std::nullopt);
  }
  auto object = MediaFromRow(result.value().rows.front());
  if (!object.ok()) {
    return Result<std::optional<MediaObject>>::Err(object.error());
  }
  return Result<std::optional<MediaObject>>::Ok(std::move(object).value());
}

Status MySqlMediaRepository::MarkDeleting(std::uint64_t id,
                                          std::chrono::system_clock::time_point updated_at) {
  const std::string sql =
      "UPDATE media_objects SET status = 2, updated_at = ? WHERE id = ? AND status = 1";
  auto result = client_.Execute(sql, {MySqlParam(internal::FormatUtc(updated_at)), MySqlParam(id)});
  if (!result.ok()) {
    return Status::Err(result.error());
  }
  return Status::Ok();
}

Result<std::vector<MediaObject>> MySqlMediaRepository::ListOrphanedBefore(
    std::chrono::system_clock::time_point created_before, std::size_t limit) {
  const std::string sql = std::string("SELECT ") + kSelectColumnsAliased +
                          " FROM media_objects m LEFT JOIN note_media nm ON nm.media_id = m.id"
                          " WHERE m.status = 1 AND m.created_at < ? AND nm.media_id IS NULL"
                          " ORDER BY m.id ASC LIMIT ?";
  auto result = client_.Execute(sql, {MySqlParam(internal::FormatUtc(created_before)),
                                      MySqlParam(static_cast<uint64_t>(limit))});
  if (!result.ok()) {
    return Result<std::vector<MediaObject>>::Err(result.error());
  }
  std::vector<MediaObject> objects;
  objects.reserve(result.value().rows.size());
  for (const MySqlRow& row : result.value().rows) {
    auto object = MediaFromRow(row);
    if (!object.ok()) {
      return Result<std::vector<MediaObject>>::Err(object.error());
    }
    objects.push_back(std::move(object).value());
  }
  return Result<std::vector<MediaObject>>::Ok(std::move(objects));
}

Result<std::vector<MediaObject>> MySqlMediaRepository::ListDeletingBefore(
    std::chrono::system_clock::time_point updated_before, std::size_t limit) {
  const std::string sql = std::string("SELECT ") + kSelectColumnsAliased +
                          " FROM media_objects m WHERE m.status = 2 AND m.updated_at < ?"
                          " ORDER BY m.id ASC LIMIT ?";
  auto result = client_.Execute(sql, {MySqlParam(internal::FormatUtc(updated_before)),
                                      MySqlParam(static_cast<uint64_t>(limit))});
  if (!result.ok()) {
    return Result<std::vector<MediaObject>>::Err(result.error());
  }
  std::vector<MediaObject> objects;
  objects.reserve(result.value().rows.size());
  for (const MySqlRow& row : result.value().rows) {
    auto object = MediaFromRow(row);
    if (!object.ok()) {
      return Result<std::vector<MediaObject>>::Err(object.error());
    }
    objects.push_back(std::move(object).value());
  }
  return Result<std::vector<MediaObject>>::Ok(std::move(objects));
}

Result<bool> MySqlMediaRepository::MarkDeletingIfUnreferenced(
    std::uint64_t id, std::chrono::system_clock::time_point created_before,
    std::chrono::system_clock::time_point updated_at) {
  const std::string sql =
      "UPDATE media_objects m SET m.status = 2, m.updated_at = ?"
      " WHERE m.id = ? AND m.status = 1 AND m.created_at < ?"
      " AND NOT EXISTS (SELECT 1 FROM note_media nm WHERE nm.media_id = m.id)";
  auto result = client_.Execute(sql, {MySqlParam(internal::FormatUtc(updated_at)), MySqlParam(id),
                                      MySqlParam(internal::FormatUtc(created_before))});
  if (!result.ok()) {
    return Result<bool>::Err(result.error());
  }
  return Result<bool>::Ok(result.value().affected_rows > 0);
}

Status MySqlMediaRepository::Delete(std::uint64_t id) {
  auto result = client_.Execute("DELETE FROM media_objects WHERE id = ?", {MySqlParam(id)});
  if (!result.ok()) {
    return Status::Err(result.error());
  }
  return Status::Ok();
}

}  // namespace media
}  // namespace imagenote
