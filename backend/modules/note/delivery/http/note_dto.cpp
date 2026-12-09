#include "modules/note/delivery/http/note_dto.h"

#include <charconv>
#include <chrono>
#include <ctime>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "delivery/http/json_reader.h"
#include "delivery/http/query_string.h"
#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", std::move(detail), ""};
}

std::string FormatApiTime(std::chrono::system_clock::time_point time) {
  const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
  std::tm utc{};
  gmtime_r(&seconds, &utc);
  char buffer[32];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
  return std::string(buffer);
}

Result<JsonReader> ParseBody(const HttpRequestContext& request) {
  if (request.body.empty()) {
    return Result<JsonReader>::Err(Invalid("request body is required"));
  }
  return JsonReader::Parse(request.body);
}

}  // namespace

Result<CreateNoteDto> ParseCreateNote(const HttpRequestContext& request) {
  auto reader = ParseBody(request);
  if (!reader.ok()) return Result<CreateNoteDto>::Err(reader.error());

  auto title = reader.value().GetString("title");
  if (!title.ok()) return Result<CreateNoteDto>::Err(title.error());

  CreateNoteDto dto;
  dto.title = std::move(title).value();
  if (reader.value().Has("content")) {
    auto content = reader.value().GetString("content");
    if (!content.ok()) return Result<CreateNoteDto>::Err(content.error());
    dto.content = std::move(content).value();
  }
  if (reader.value().Has("media_ids")) {
    auto ids = reader.value().GetUInt64Array("media_ids");
    if (!ids.ok()) return Result<CreateNoteDto>::Err(ids.error());
    dto.media_ids = std::move(ids).value();
  }
  return Result<CreateNoteDto>::Ok(std::move(dto));
}

Result<UpdateNoteDto> ParseUpdateNote(const HttpRequestContext& request) {
  auto reader = ParseBody(request);
  if (!reader.ok()) return Result<UpdateNoteDto>::Err(reader.error());

  UpdateNoteDto dto;
  if (reader.value().Has("title")) {
    auto title = reader.value().GetString("title");
    if (!title.ok()) return Result<UpdateNoteDto>::Err(title.error());
    dto.title = std::move(title).value();
  }
  if (reader.value().Has("content")) {
    auto content = reader.value().GetString("content");
    if (!content.ok()) return Result<UpdateNoteDto>::Err(content.error());
    dto.content = std::move(content).value();
  }
  if (reader.value().Has("media_ids")) {
    auto ids = reader.value().GetUInt64Array("media_ids");
    if (!ids.ok()) return Result<UpdateNoteDto>::Err(ids.error());
    dto.media_ids = std::move(ids).value();
  }
  if (!dto.title.has_value() && !dto.content.has_value() && !dto.media_ids.has_value()) {
    return Result<UpdateNoteDto>::Err(Invalid("no fields to update"));
  }
  return Result<UpdateNoteDto>::Ok(std::move(dto));
}

Result<ListNotesQuery> ParseListNotesQuery(const HttpRequestContext& request) {
  auto params = ParseQueryString(request.query);
  if (!params.ok()) return Result<ListNotesQuery>::Err(params.error());

  ListNotesQuery query;
  const auto cursor = params.value().find("cursor");
  if (cursor != params.value().end()) {
    auto decoded = DecodeNoteCursor(cursor->second);
    if (!decoded.ok()) return Result<ListNotesQuery>::Err(decoded.error());
    query.cursor = decoded.value();
  }
  const auto limit = params.value().find("limit");
  if (limit != params.value().end()) {
    std::uint64_t value = 0;
    const char* begin = limit->second.data();
    const char* end = begin + limit->second.size();
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc() || parsed.ptr != end || value == 0 || value > 50) {
      return Result<ListNotesQuery>::Err(Invalid("limit must be 1-50"));
    }
    query.limit = static_cast<std::size_t>(value);
  }
  return Result<ListNotesQuery>::Ok(query);
}

Result<ListRankingsRequest> ParseListRankingsQuery(const HttpRequestContext& request) {
  auto params = ParseQueryString(request.query);
  if (!params.ok()) return Result<ListRankingsRequest>::Err(params.error());

  ListRankingsRequest query;
  const auto sort = params.value().find("sort");
  if (sort != params.value().end()) {
    if (sort->second == "likes") {
      query.sort = RankingSort::kLikes;
    } else if (sort->second == "views") {
      query.sort = RankingSort::kViews;
    } else {
      return Result<ListRankingsRequest>::Err(Invalid("sort must be likes or views"));
    }
  }
  const auto cursor = params.value().find("cursor");
  if (cursor != params.value().end()) {
    auto decoded = DecodeRankingCursor(cursor->second);
    if (!decoded.ok()) return Result<ListRankingsRequest>::Err(decoded.error());
    if (decoded.value().sort != query.sort) {
      return Result<ListRankingsRequest>::Err(Invalid("ranking cursor does not match sort"));
    }
    query.cursor = decoded.value();
  }
  const auto limit = params.value().find("limit");
  if (limit != params.value().end()) {
    std::uint64_t value = 0;
    const char* begin = limit->second.data();
    const char* end = begin + limit->second.size();
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc() || parsed.ptr != end || value == 0 || value > 50) {
      return Result<ListRankingsRequest>::Err(Invalid("limit must be 1-50"));
    }
    query.limit = static_cast<std::size_t>(value);
  }
  return Result<ListRankingsRequest>::Ok(query);
}

JsonObject NoteJson(const NoteWithMedia& note) {
  JsonObject object;
  object.AddInt64("id", static_cast<std::int64_t>(note.note.id));
  object.AddInt64("author_user_id", static_cast<std::int64_t>(note.note.author_user_id));
  object.AddString("title", note.note.title);
  object.AddString("content", note.note.content);
  object.AddInt64("view_count", static_cast<std::int64_t>(note.note.view_count));
  std::vector<std::int64_t> media_ids;
  media_ids.reserve(note.media_ids.size());
  for (const std::uint64_t id : note.media_ids) {
    media_ids.push_back(static_cast<std::int64_t>(id));
  }
  object.AddInt64Array("media_ids", media_ids);
  object.AddString("created_at", FormatApiTime(note.note.created_at));
  object.AddString("updated_at", FormatApiTime(note.note.updated_at));
  return object;
}

JsonObject RankedNoteJson(const RankedNote& note) {
  JsonObject object = NoteJson(note.note);
  object.AddInt64("like_count", static_cast<std::int64_t>(note.like_count));
  object.AddInt64("comment_count", static_cast<std::int64_t>(note.comment_count));
  return object;
}

JsonObject RankingListJson(const RankingListResult& result, RankingSort sort) {
  JsonObject data;
  std::vector<JsonObject> items;
  items.reserve(result.notes.size());
  for (const RankedNote& note : result.notes) {
    items.push_back(RankedNoteJson(note));
  }
  data.AddString("sort", sort == RankingSort::kLikes ? "likes" : "views");
  data.AddObjectArray("items", items);
  if (result.next_cursor.has_value()) {
    data.AddString("next_cursor", *result.next_cursor);
  } else {
    data.AddNull("next_cursor");
  }
  return data;
}

JsonObject NoteListJson(const NoteListResult& result) {
  JsonObject data;
  std::vector<JsonObject> items;
  items.reserve(result.notes.size());
  for (const NoteWithMedia& note : result.notes) {
    items.push_back(NoteJson(note));
  }
  data.AddObjectArray("items", items);
  if (result.next_cursor.has_value()) {
    data.AddString("next_cursor", *result.next_cursor);
  } else {
    data.AddNull("next_cursor");
  }
  return data;
}

}  // namespace note
}  // namespace imagenote
