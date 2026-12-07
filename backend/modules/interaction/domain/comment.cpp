#include "modules/interaction/domain/comment.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace interaction {
namespace {
constexpr std::size_t kMaxContentBytes = 1000;

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid comment", std::move(detail), ""};
}

bool ForbiddenControl(char raw) {
  const auto c = static_cast<unsigned char>(raw);
  if (c == '\0') return true;
  if (c == '\n' || c == '\r' || c == '\t') return false;
  return std::iscntrl(c) != 0;
}
}  // namespace

Result<std::string> NormalizeCommentContent(std::string_view content) {
  std::size_t begin = 0;
  while (begin < content.size() && std::isspace(static_cast<unsigned char>(content[begin])) != 0) {
    ++begin;
  }
  std::size_t end = content.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(content[end - 1])) != 0) {
    --end;
  }
  std::string normalized(content.substr(begin, end - begin));
  if (normalized.empty()) {
    return Result<std::string>::Err(Invalid("content is required"));
  }
  if (normalized.size() > kMaxContentBytes) {
    return Result<std::string>::Err(Invalid("content must be at most 1000 bytes"));
  }
  for (const char c : normalized) {
    if (ForbiddenControl(c)) {
      return Result<std::string>::Err(Invalid("content contains control characters"));
    }
  }
  return Result<std::string>::Ok(std::move(normalized));
}

}  // namespace interaction
}  // namespace imagenote
