#include "modules/note/domain/note.h"

#include <cctype>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

constexpr std::size_t kMaxTitleBytes = 120;
constexpr std::size_t kMaxContentBytes = 10000;
constexpr std::size_t kMaxMediaIds = 9;

Error Invalid(const char* message, std::string detail) {
  return Error{ErrorCode::kInvalidArgument, message, std::move(detail), ""};
}

std::string TrimAscii(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return std::string(text.substr(begin, end - begin));
}

bool ForbiddenControl(std::string_view text, bool allow_multiline) {
  for (const char raw : text) {
    const auto c = static_cast<unsigned char>(raw);
    if (c == '\0') {
      return true;
    }
    if (allow_multiline && (c == '\n' || c == '\r' || c == '\t')) {
      continue;
    }
    if (std::iscntrl(c) != 0) {
      return true;
    }
  }
  return false;
}

}  // namespace

Result<std::string> NormalizeTitle(std::string_view title) {
  std::string normalized = TrimAscii(title);
  if (normalized.empty() || normalized.size() > kMaxTitleBytes) {
    return Result<std::string>::Err(Invalid("invalid note", "title must be 1-120 bytes"));
  }
  if (ForbiddenControl(normalized, false)) {
    return Result<std::string>::Err(Invalid("invalid note", "title contains control characters"));
  }
  return Result<std::string>::Ok(std::move(normalized));
}

Status ValidateContent(std::string_view content) {
  if (content.size() > kMaxContentBytes) {
    return Status::Err(Invalid("invalid note", "content must be at most 10000 bytes"));
  }
  if (ForbiddenControl(content, true)) {
    return Status::Err(Invalid("invalid note", "content contains control characters"));
  }
  return Status::Ok();
}

Result<std::vector<std::uint64_t>> NormalizeMediaIds(const std::vector<std::uint64_t>& media_ids) {
  if (media_ids.size() > kMaxMediaIds) {
    return Result<std::vector<std::uint64_t>>::Err(
        Invalid("invalid note", "at most 9 media ids are allowed"));
  }
  std::set<std::uint64_t> seen;
  for (const std::uint64_t id : media_ids) {
    if (id == 0) {
      return Result<std::vector<std::uint64_t>>::Err(
          Invalid("invalid note", "media id must be positive"));
    }
    if (!seen.insert(id).second) {
      return Result<std::vector<std::uint64_t>>::Err(
          Invalid("invalid note", "media ids must be unique"));
    }
  }
  return Result<std::vector<std::uint64_t>>::Ok(media_ids);
}

}  // namespace note
}  // namespace imagenote
