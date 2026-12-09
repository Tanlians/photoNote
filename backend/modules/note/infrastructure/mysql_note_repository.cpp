#include "modules/note/infrastructure/mysql_note_repository.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "modules/note/infrastructure/mysql_mapping.h"
#include "platform/mysql/mysql_types.h"
#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

constexpr char kSelectColumns[] =
    "id, author_user_id, title, content, view_count, created_at, updated_at";

constexpr char kSelectColumnsAliased[] =
    "n.id AS id, n.author_user_id AS author_user_id, n.title AS title, n.content AS content, "
    "n.view_count AS view_count, n.created_at AS created_at, n.updated_at AS updated_at";

Error MappingError(std::string detail) {
  return Error{ErrorCode::kInternal, "note mapping failed", std::move(detail), ""};
}

Result<Note> NoteFromRow(const MySqlRow& row) {
  auto id = internal::UInt64Field(row, "id");
  if (!id.ok()) return Result<Note>::Err(id.error());
  auto author = internal::UInt64Field(row, "author_user_id");
  if (!author.ok()) return Result<Note>::Err(author.error());
  auto title = internal::StringField(row, "title");
  if (!title.ok()) return Result<Note>::Err(title.error());
  auto content = internal::StringField(row, "content");
  if (!content.ok()) return Result<Note>::Err(content.error());
  auto view_count = internal::UInt64Field(row, "view_count");
  if (!view_count.ok()) return Result<Note>::Err(view_count.error());
  auto created = internal::TimeField(row, "created_at");
  if (!created.ok()) return Result<Note>::Err(created.error());
  auto updated = internal::TimeField(row, "updated_at");
  if (!updated.ok()) return Result<Note>::Err(updated.error());

  Note note;
  note.id = id.value();
  note.author_user_id = author.value();
  note.title = std::move(title).value();
  note.content = std::move(content).value();
  note.view_count = view_count.value();
  note.created_at = created.value();
  note.updated_at = updated.value();
  return Result<Note>::Ok(std::move(note));
}

Status InsertMedia(IMySqlTransaction& tx, std::uint64_t note_id,
                   const std::vector<std::uint64_t>& media_ids) {
  for (std::size_t i = 0; i < media_ids.size(); ++i) {
    auto inserted = tx.Execute(
        "INSERT INTO note_media (note_id, media_id, sort_order) VALUES (?, ?, ?)",
        {MySqlParam(note_id), MySqlParam(media_ids[i]), MySqlParam(static_cast<std::int64_t>(i))});
    if (!inserted.ok()) {
      return Status::Err(inserted.error());
    }
  }
  return Status::Ok();
}

}  // namespace

MySqlNoteRepository::MySqlNoteRepository(IMySqlClient& client) : client_(client) {
}

Result<std::uint64_t> MySqlNoteRepository::Create(const Note& note,
                                                  const std::vector<std::uint64_t>& media_ids) {
  auto tx_result = client_.BeginTransaction(false);
  if (!tx_result.ok()) {
    return Result<std::uint64_t>::Err(tx_result.error());
  }
  std::unique_ptr<IMySqlTransaction> tx = std::move(tx_result).value();
  auto inserted = tx->Execute(
      "INSERT INTO notes (author_user_id, title, content, created_at, updated_at) "
      "VALUES (?, ?, ?, ?, ?)",
      {MySqlParam(note.author_user_id), MySqlParam(note.title), MySqlParam(note.content),
       MySqlParam(internal::FormatUtc(note.created_at)),
       MySqlParam(internal::FormatUtc(note.updated_at))});
  if (!inserted.ok()) {
    (void)tx->Rollback();
    return Result<std::uint64_t>::Err(inserted.error());
  }
  const std::uint64_t note_id = inserted.value().last_insert_id;
  if (note_id == 0) {
    (void)tx->Rollback();
    return Result<std::uint64_t>::Err(MappingError("insert did not return an id"));
  }
  const Status media = InsertMedia(*tx, note_id, media_ids);
  if (!media.ok()) {
    (void)tx->Rollback();
    return Result<std::uint64_t>::Err(media.error());
  }
  const Status committed = tx->Commit();
  if (!committed.ok()) {
    return Result<std::uint64_t>::Err(committed.error());
  }
  return Result<std::uint64_t>::Ok(note_id);
}

Result<std::optional<NoteWithMedia>> MySqlNoteRepository::FindById(std::uint64_t note_id) {
  const std::string sql =
      std::string("SELECT ") + kSelectColumns + " FROM notes WHERE id = ? LIMIT 1";
  auto result = client_.Execute(sql, {MySqlParam(note_id)});
  if (!result.ok()) {
    return Result<std::optional<NoteWithMedia>>::Err(result.error());
  }
  if (result.value().rows.empty()) {
    return Result<std::optional<NoteWithMedia>>::Ok(std::nullopt);
  }
  auto note = NoteFromRow(result.value().rows.front());
  if (!note.ok()) return Result<std::optional<NoteWithMedia>>::Err(note.error());
  auto media_ids = LoadMediaIds(note_id);
  if (!media_ids.ok()) return Result<std::optional<NoteWithMedia>>::Err(media_ids.error());

  NoteWithMedia object;
  object.note = std::move(note).value();
  object.media_ids = std::move(media_ids).value();
  return Result<std::optional<NoteWithMedia>>::Ok(std::move(object));
}

Status MySqlNoteRepository::Update(const Note& note, const std::vector<std::uint64_t>& media_ids,
                                   std::chrono::system_clock::time_point updated_at) {
  auto tx_result = client_.BeginTransaction(false);
  if (!tx_result.ok()) return Status::Err(tx_result.error());
  std::unique_ptr<IMySqlTransaction> tx = std::move(tx_result).value();

  auto updated = tx->Execute("UPDATE notes SET title = ?, content = ?, updated_at = ? WHERE id = ?",
                             {MySqlParam(note.title), MySqlParam(note.content),
                              MySqlParam(internal::FormatUtc(updated_at)), MySqlParam(note.id)});
  if (!updated.ok()) {
    (void)tx->Rollback();
    return Status::Err(updated.error());
  }
  auto deleted = tx->Execute("DELETE FROM note_media WHERE note_id = ?", {MySqlParam(note.id)});
  if (!deleted.ok()) {
    (void)tx->Rollback();
    return Status::Err(deleted.error());
  }
  const Status media = InsertMedia(*tx, note.id, media_ids);
  if (!media.ok()) {
    (void)tx->Rollback();
    return media;
  }
  return tx->Commit();
}

Status MySqlNoteRepository::Delete(std::uint64_t note_id) {
  auto deleted = client_.Execute("DELETE FROM notes WHERE id = ?", {MySqlParam(note_id)});
  if (!deleted.ok()) return Status::Err(deleted.error());
  return Status::Ok();
}

Status MySqlNoteRepository::IncrementViewCount(std::uint64_t note_id) {
  auto updated = client_.Execute("UPDATE notes SET view_count = view_count + 1 WHERE id = ?",
                                 {MySqlParam(note_id)});
  if (!updated.ok()) return Status::Err(updated.error());
  return Status::Ok();
}

Result<std::vector<std::uint64_t>> MySqlNoteRepository::LoadMediaIds(std::uint64_t note_id) {
  auto result =
      client_.Execute("SELECT media_id FROM note_media WHERE note_id = ? ORDER BY sort_order",
                      {MySqlParam(note_id)});
  if (!result.ok()) return Result<std::vector<std::uint64_t>>::Err(result.error());
  std::vector<std::uint64_t> ids;
  ids.reserve(result.value().rows.size());
  for (const MySqlRow& row : result.value().rows) {
    auto id = internal::UInt64Field(row, "media_id");
    if (!id.ok()) return Result<std::vector<std::uint64_t>>::Err(id.error());
    ids.push_back(id.value());
  }
  return Result<std::vector<std::uint64_t>>::Ok(std::move(ids));
}

Result<std::map<std::uint64_t, std::vector<std::uint64_t>>>
MySqlNoteRepository::LoadMediaIdsForNotes(const std::vector<std::uint64_t>& note_ids) {
  std::map<std::uint64_t, std::vector<std::uint64_t>> by_note;
  if (note_ids.empty()) {
    return Result<std::map<std::uint64_t, std::vector<std::uint64_t>>>::Ok(std::move(by_note));
  }

  std::string sql = "SELECT note_id, media_id FROM note_media WHERE note_id IN (";
  std::vector<MySqlParam> params;
  params.reserve(note_ids.size());
  for (std::size_t i = 0; i < note_ids.size(); ++i) {
    if (i != 0) sql += ", ";
    sql += "?";
    params.emplace_back(note_ids[i]);
  }
  sql += ") ORDER BY note_id, sort_order";

  auto result = client_.Execute(sql, params);
  if (!result.ok()) {
    return Result<std::map<std::uint64_t, std::vector<std::uint64_t>>>::Err(result.error());
  }
  for (const MySqlRow& row : result.value().rows) {
    auto note_id = internal::UInt64Field(row, "note_id");
    if (!note_id.ok()) {
      return Result<std::map<std::uint64_t, std::vector<std::uint64_t>>>::Err(note_id.error());
    }
    auto media_id = internal::UInt64Field(row, "media_id");
    if (!media_id.ok()) {
      return Result<std::map<std::uint64_t, std::vector<std::uint64_t>>>::Err(media_id.error());
    }
    by_note[note_id.value()].push_back(media_id.value());
  }
  return Result<std::map<std::uint64_t, std::vector<std::uint64_t>>>::Ok(std::move(by_note));
}

Result<NotePage> MySqlNoteRepository::ListWithAuthor(std::optional<std::uint64_t> author_user_id,
                                                     const std::optional<NoteCursor>& cursor,
                                                     std::size_t limit) {
  std::string sql = std::string("SELECT ") + kSelectColumns + " FROM notes";
  std::vector<std::string> conditions;
  std::vector<MySqlParam> params;
  if (author_user_id.has_value()) {
    conditions.push_back("author_user_id = ?");
    params.emplace_back(*author_user_id);
  }
  if (cursor.has_value()) {
    const std::string time = internal::FormatUtc(cursor->created_at);
    conditions.push_back("(created_at < ? OR (created_at = ? AND id < ?))");
    params.emplace_back(time);
    params.emplace_back(time);
    params.emplace_back(cursor->id);
  }
  if (!conditions.empty()) {
    sql += " WHERE ";
    for (std::size_t i = 0; i < conditions.size(); ++i) {
      if (i != 0) sql += " AND ";
      sql += conditions[i];
    }
  }
  sql += " ORDER BY created_at DESC, id DESC LIMIT ?";
  params.emplace_back(static_cast<std::int64_t>(limit + 1));

  auto result = client_.Execute(sql, params);
  if (!result.ok()) return Result<NotePage>::Err(result.error());

  NotePage page;
  const std::size_t count = result.value().rows.size();
  const std::size_t wanted = count > limit ? limit : count;
  page.has_more = count > limit;
  page.notes.reserve(wanted);
  std::vector<std::uint64_t> note_ids;
  note_ids.reserve(wanted);
  for (std::size_t i = 0; i < wanted; ++i) {
    auto note = NoteFromRow(result.value().rows[i]);
    if (!note.ok()) return Result<NotePage>::Err(note.error());
    NoteWithMedia item;
    item.note = std::move(note).value();
    note_ids.push_back(item.note.id);
    page.notes.push_back(std::move(item));
  }

  auto media = LoadMediaIdsForNotes(note_ids);
  if (!media.ok()) return Result<NotePage>::Err(media.error());
  for (NoteWithMedia& item : page.notes) {
    const auto found = media.value().find(item.note.id);
    if (found != media.value().end()) {
      item.media_ids = found->second;
    }
  }
  return Result<NotePage>::Ok(std::move(page));
}

Result<NotePage> MySqlNoteRepository::ListLatest(const std::optional<NoteCursor>& cursor,
                                                 std::size_t limit) {
  return ListWithAuthor(std::nullopt, cursor, limit);
}

Result<NotePage> MySqlNoteRepository::ListByUser(std::uint64_t author_user_id,
                                                 const std::optional<NoteCursor>& cursor,
                                                 std::size_t limit) {
  return ListWithAuthor(author_user_id, cursor, limit);
}

Result<RankingPage> MySqlNoteRepository::ListRanked(RankingSort sort,
                                                    const std::optional<RankingCursor>& cursor,
                                                    std::size_t limit) {
  const bool by_likes = sort == RankingSort::kLikes;
  std::vector<MySqlParam> params;
  std::string sql;

  if (by_likes) {
    sql =
        "SELECT ranked.id AS id, ranked.author_user_id AS author_user_id, "
        "ranked.title AS title, ranked.content AS content, "
        "ranked.view_count AS view_count, ranked.created_at AS created_at, "
        "ranked.updated_at AS updated_at, ranked.like_count AS like_count, "
        "ranked.comment_count AS comment_count "
        "FROM ("
        "SELECT n.id AS id, n.author_user_id AS author_user_id, n.title AS title, "
        "n.content AS content, n.view_count AS view_count, n.created_at AS created_at, "
        "n.updated_at AS updated_at, COALESCE(l.like_count, 0) AS like_count, "
        "COALESCE(c.comment_count, 0) AS comment_count "
        "FROM notes n "
        "LEFT JOIN (SELECT note_id, COUNT(*) AS like_count FROM note_likes GROUP BY note_id) l "
        "ON l.note_id = n.id "
        "LEFT JOIN (SELECT note_id, COUNT(*) AS comment_count FROM comments GROUP BY note_id) c "
        "ON c.note_id = n.id"
        ") ranked";
    if (cursor.has_value()) {
      const std::string time = internal::FormatUtc(cursor->created_at);
      sql +=
          " WHERE (ranked.like_count < ? OR (ranked.like_count = ? AND "
          "(ranked.created_at < ? OR (ranked.created_at = ? AND ranked.id < ?))))";
      params.emplace_back(cursor->score);
      params.emplace_back(cursor->score);
      params.emplace_back(time);
      params.emplace_back(time);
      params.emplace_back(cursor->id);
    }
    sql += " ORDER BY ranked.like_count DESC, ranked.created_at DESC, ranked.id DESC LIMIT ?";
  } else {
    sql = std::string("SELECT ") + kSelectColumnsAliased +
          ", (SELECT COUNT(*) FROM note_likes l WHERE l.note_id = n.id) AS like_count"
          ", (SELECT COUNT(*) FROM comments c WHERE c.note_id = n.id) AS comment_count"
          " FROM notes n";
    if (cursor.has_value()) {
      const std::string time = internal::FormatUtc(cursor->created_at);
      sql +=
          " WHERE (n.view_count < ? OR (n.view_count = ? AND "
          "(n.created_at < ? OR (n.created_at = ? AND n.id < ?))))";
      params.emplace_back(cursor->score);
      params.emplace_back(cursor->score);
      params.emplace_back(time);
      params.emplace_back(time);
      params.emplace_back(cursor->id);
    }
    sql += " ORDER BY n.view_count DESC, n.created_at DESC, n.id DESC LIMIT ?";
  }
  params.emplace_back(static_cast<std::int64_t>(limit + 1));

  auto result = client_.Execute(sql, params);
  if (!result.ok()) return Result<RankingPage>::Err(result.error());

  RankingPage page;
  const std::size_t count = result.value().rows.size();
  const std::size_t wanted = count > limit ? limit : count;
  page.has_more = count > limit;
  page.notes.reserve(wanted);
  std::vector<std::uint64_t> note_ids;
  note_ids.reserve(wanted);
  for (std::size_t i = 0; i < wanted; ++i) {
    const MySqlRow& row = result.value().rows[i];
    auto note = NoteFromRow(row);
    if (!note.ok()) return Result<RankingPage>::Err(note.error());
    auto like_count = internal::UInt64Field(row, "like_count");
    if (!like_count.ok()) return Result<RankingPage>::Err(like_count.error());
    auto comment_count = internal::UInt64Field(row, "comment_count");
    if (!comment_count.ok()) return Result<RankingPage>::Err(comment_count.error());

    RankedNote item;
    item.note.note = std::move(note).value();
    item.like_count = like_count.value();
    item.comment_count = comment_count.value();
    note_ids.push_back(item.note.note.id);
    page.notes.push_back(std::move(item));
  }

  auto media = LoadMediaIdsForNotes(note_ids);
  if (!media.ok()) return Result<RankingPage>::Err(media.error());
  for (RankedNote& item : page.notes) {
    const auto found = media.value().find(item.note.note.id);
    if (found != media.value().end()) {
      item.note.media_ids = found->second;
    }
  }
  return Result<RankingPage>::Ok(std::move(page));
}

}  // namespace note
}  // namespace imagenote
