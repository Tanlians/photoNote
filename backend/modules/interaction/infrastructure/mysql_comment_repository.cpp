#include "modules/interaction/infrastructure/mysql_comment_repository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "modules/interaction/infrastructure/mysql_mapping.h"
#include "platform/mysql/mysql_types.h"
#include "shared/error.h"

namespace imagenote {
namespace interaction {
namespace {
constexpr char kSelectColumns[] = "id, note_id, author_user_id, content, created_at";

Error MappingError(std::string detail) {
  return Error{ErrorCode::kInternal, "comment mapping failed", std::move(detail), ""};
}

Result<Comment> CommentFromRow(const MySqlRow& row) {
  auto id = internal::UInt64Field(row, "id");
  if (!id.ok()) return Result<Comment>::Err(id.error());
  auto note_id = internal::UInt64Field(row, "note_id");
  if (!note_id.ok()) return Result<Comment>::Err(note_id.error());
  auto author = internal::UInt64Field(row, "author_user_id");
  if (!author.ok()) return Result<Comment>::Err(author.error());
  auto content = internal::StringField(row, "content");
  if (!content.ok()) return Result<Comment>::Err(content.error());
  auto created = internal::TimeField(row, "created_at");
  if (!created.ok()) return Result<Comment>::Err(created.error());

  Comment comment;
  comment.id = id.value();
  comment.note_id = note_id.value();
  comment.author_user_id = author.value();
  comment.content = std::move(content).value();
  comment.created_at = created.value();
  return Result<Comment>::Ok(std::move(comment));
}
}  // namespace

MySqlCommentRepository::MySqlCommentRepository(IMySqlClient& client) : client_(client) {
}

Result<std::uint64_t> MySqlCommentRepository::Create(const Comment& comment) {
  auto result = client_.Execute(
      "INSERT INTO comments (note_id, author_user_id, content, created_at) VALUES (?, ?, ?, ?)",
      {MySqlParam(comment.note_id), MySqlParam(comment.author_user_id), MySqlParam(comment.content),
       MySqlParam(internal::FormatUtc(comment.created_at))});
  if (!result.ok()) return Result<std::uint64_t>::Err(result.error());
  if (result.value().last_insert_id == 0) {
    return Result<std::uint64_t>::Err(MappingError("insert did not return an id"));
  }
  return Result<std::uint64_t>::Ok(result.value().last_insert_id);
}

Result<std::optional<Comment>> MySqlCommentRepository::FindById(std::uint64_t comment_id) {
  const std::string sql =
      std::string("SELECT ") + kSelectColumns + " FROM comments WHERE id = ? LIMIT 1";
  auto result = client_.Execute(sql, {MySqlParam(comment_id)});
  if (!result.ok()) return Result<std::optional<Comment>>::Err(result.error());
  if (result.value().rows.empty()) {
    return Result<std::optional<Comment>>::Ok(std::nullopt);
  }
  auto comment = CommentFromRow(result.value().rows.front());
  if (!comment.ok()) return Result<std::optional<Comment>>::Err(comment.error());
  return Result<std::optional<Comment>>::Ok(std::move(comment).value());
}

Status MySqlCommentRepository::Delete(std::uint64_t comment_id) {
  auto result = client_.Execute("DELETE FROM comments WHERE id = ?", {MySqlParam(comment_id)});
  if (!result.ok()) return Status::Err(result.error());
  return Status::Ok();
}

Result<std::uint64_t> MySqlCommentRepository::Count(std::uint64_t note_id) {
  auto result = client_.Execute("SELECT COUNT(*) AS count FROM comments WHERE note_id = ?",
                                {MySqlParam(note_id)});
  if (!result.ok()) return Result<std::uint64_t>::Err(result.error());
  if (result.value().rows.empty() || result.value().rows[0].fields.empty()) {
    return Result<std::uint64_t>::Err(MappingError("missing comment count"));
  }
  try {
    return Result<std::uint64_t>::Ok(std::stoull(result.value().rows[0].fields[0].value));
  } catch (...) {
    return Result<std::uint64_t>::Err(MappingError("invalid comment count"));
  }
}

Result<std::vector<Comment>> MySqlCommentRepository::ListByNote(std::uint64_t note_id,
                                                                std::size_t limit) {
  const std::string sql =
      std::string("SELECT ") + kSelectColumns +
      " FROM comments WHERE note_id = ? ORDER BY created_at ASC, id ASC LIMIT ?";
  auto result =
      client_.Execute(sql, {MySqlParam(note_id), MySqlParam(static_cast<std::int64_t>(limit))});
  if (!result.ok()) return Result<std::vector<Comment>>::Err(result.error());
  std::vector<Comment> comments;
  comments.reserve(result.value().rows.size());
  for (const MySqlRow& row : result.value().rows) {
    auto comment = CommentFromRow(row);
    if (!comment.ok()) return Result<std::vector<Comment>>::Err(comment.error());
    comments.push_back(std::move(comment).value());
  }
  return Result<std::vector<Comment>>::Ok(std::move(comments));
}

}  // namespace interaction
}  // namespace imagenote
