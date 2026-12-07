#include "modules/note/domain/note_cursor.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>

#include "shared/error.h"

namespace imagenote {
namespace note {

Result<NoteCursor> DecodeNoteCursor(std::string_view text) {
  const std::size_t colon = text.find(':');
  if (colon == std::string_view::npos || text.find(':', colon + 1) != std::string_view::npos) {
    return Result<NoteCursor>::Err(Error{ErrorCode::kInvalidArgument, "invalid cursor", "", ""});
  }
  std::uint64_t seconds = 0;
  std::uint64_t id = 0;
  const char* sec_begin = text.data();
  const char* sec_end = sec_begin + colon;
  const auto sec_parsed = std::from_chars(sec_begin, sec_end, seconds);
  const char* id_begin = text.data() + colon + 1;
  const char* id_end = text.data() + text.size();
  const auto id_parsed = std::from_chars(id_begin, id_end, id);
  if (sec_parsed.ec != std::errc() || sec_parsed.ptr != sec_end || id_parsed.ec != std::errc() ||
      id_parsed.ptr != id_end || id == 0) {
    return Result<NoteCursor>::Err(Error{ErrorCode::kInvalidArgument, "invalid cursor", "", ""});
  }
  NoteCursor cursor;
  cursor.created_at = std::chrono::system_clock::time_point{std::chrono::seconds{seconds}};
  cursor.id = id;
  return Result<NoteCursor>::Ok(cursor);
}

std::string EncodeNoteCursor(const NoteCursor& cursor) {
  const auto seconds =
      std::chrono::duration_cast<std::chrono::seconds>(cursor.created_at.time_since_epoch());
  return std::to_string(seconds.count()) + ":" + std::to_string(cursor.id);
}

}  // namespace note
}  // namespace imagenote
