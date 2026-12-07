#include "modules/interaction/delivery/http/comment_dto.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "delivery/http/json_reader.h"
#include "delivery/http/query_string.h"
#include "shared/error.h"

namespace imagenote {
namespace interaction {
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
}  // namespace

Result<CommentContentDto> ParseCommentContent(const HttpRequestContext& request) {
  if (request.body.empty()) return Result<CommentContentDto>::Err(Invalid("body is required"));
  auto reader = JsonReader::Parse(request.body);
  if (!reader.ok()) return Result<CommentContentDto>::Err(reader.error());
  auto content = reader.value().GetString("content");
  if (!content.ok()) return Result<CommentContentDto>::Err(content.error());
  CommentContentDto dto;
  dto.content = std::move(content).value();
  return Result<CommentContentDto>::Ok(std::move(dto));
}

Result<std::size_t> ParseCommentLimit(const HttpRequestContext& request) {
  auto params = ParseQueryString(request.query);
  if (!params.ok()) return Result<std::size_t>::Err(params.error());
  const auto limit = params.value().find("limit");
  if (limit == params.value().end()) return Result<std::size_t>::Ok(50);
  std::uint64_t value = 0;
  const char* begin = limit->second.data();
  const char* end = begin + limit->second.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end || value == 0 || value > 100) {
    return Result<std::size_t>::Err(Invalid("limit must be 1-100"));
  }
  return Result<std::size_t>::Ok(static_cast<std::size_t>(value));
}

JsonObject CommentJson(const Comment& comment) {
  JsonObject object;
  object.AddInt64("id", static_cast<std::int64_t>(comment.id));
  object.AddInt64("note_id", static_cast<std::int64_t>(comment.note_id));
  object.AddInt64("author_user_id", static_cast<std::int64_t>(comment.author_user_id));
  object.AddString("content", comment.content);
  object.AddString("created_at", FormatApiTime(comment.created_at));
  return object;
}

JsonObject CommentListJson(const std::vector<Comment>& comments) {
  JsonObject data;
  std::vector<JsonObject> items;
  items.reserve(comments.size());
  for (const Comment& comment : comments) {
    items.push_back(CommentJson(comment));
  }
  data.AddObjectArray("items", items);
  return data;
}

JsonObject LikeJson(const LikeResult& result) {
  JsonObject object;
  object.AddBool("liked", result.liked);
  object.AddInt64("like_count", static_cast<std::int64_t>(result.like_count));
  return object;
}

JsonObject SummaryJson(const InteractionSummary& summary) {
  JsonObject object;
  object.AddInt64("like_count", static_cast<std::int64_t>(summary.like_count));
  object.AddInt64("comment_count", static_cast<std::int64_t>(summary.comment_count));
  return object;
}

JsonObject LikeStateJson(const LikeState& state) {
  JsonObject object;
  object.AddBool("liked", state.liked);
  object.AddInt64("like_count", static_cast<std::int64_t>(state.like_count));
  return object;
}

}  // namespace interaction
}  // namespace imagenote
