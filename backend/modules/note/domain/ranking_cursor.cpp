#include "modules/note/domain/ranking_cursor.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>

#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

Error InvalidCursor() {
  return Error{ErrorCode::kInvalidArgument, "invalid ranking cursor", "", ""};
}

bool ParseUInt64(std::string_view text, std::uint64_t* value) {
  if (text.empty()) return false;
  const char* begin = text.data();
  const char* end = begin + text.size();
  const auto parsed = std::from_chars(begin, end, *value);
  return parsed.ec == std::errc() && parsed.ptr == end;
}

}  // namespace

Result<RankingCursor> DecodeRankingCursor(std::string_view text) {
  const std::size_t first = text.find(':');
  const std::size_t second = first == std::string_view::npos ? first : text.find(':', first + 1);
  const std::size_t third = second == std::string_view::npos ? second : text.find(':', second + 1);
  if (first == std::string_view::npos || second == std::string_view::npos ||
      third == std::string_view::npos || text.find(':', third + 1) != std::string_view::npos) {
    return Result<RankingCursor>::Err(InvalidCursor());
  }

  const std::string_view sort_text = text.substr(0, first);
  RankingSort sort = RankingSort::kLikes;
  if (sort_text == "likes") {
    sort = RankingSort::kLikes;
  } else if (sort_text == "views") {
    sort = RankingSort::kViews;
  } else {
    return Result<RankingCursor>::Err(InvalidCursor());
  }

  std::uint64_t score = 0;
  std::uint64_t seconds = 0;
  std::uint64_t id = 0;
  if (!ParseUInt64(text.substr(first + 1, second - first - 1), &score) ||
      !ParseUInt64(text.substr(second + 1, third - second - 1), &seconds) ||
      !ParseUInt64(text.substr(third + 1), &id) || id == 0) {
    return Result<RankingCursor>::Err(InvalidCursor());
  }

  RankingCursor cursor;
  cursor.sort = sort;
  cursor.score = score;
  cursor.created_at = std::chrono::system_clock::time_point{std::chrono::seconds{seconds}};
  cursor.id = id;
  return Result<RankingCursor>::Ok(cursor);
}

std::string EncodeRankingCursor(const RankingCursor& cursor) {
  const auto seconds =
      std::chrono::duration_cast<std::chrono::seconds>(cursor.created_at.time_since_epoch());
  const std::string sort = cursor.sort == RankingSort::kLikes ? "likes" : "views";
  return sort + ":" + std::to_string(cursor.score) + ":" + std::to_string(seconds.count()) + ":" +
         std::to_string(cursor.id);
}

}  // namespace note
}  // namespace imagenote
