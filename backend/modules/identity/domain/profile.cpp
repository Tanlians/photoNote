#include "modules/identity/domain/profile.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

constexpr std::size_t kMaxDisplayNameBytes = 64;
constexpr std::size_t kMaxBioBytes = 500;

Error Invalid(const char* message, std::string detail) {
  return Error{ErrorCode::kInvalidArgument, message, std::move(detail), ""};
}

bool IsAsciiSpace(unsigned char c) {
  return std::isspace(c) != 0;
}

std::string TrimAscii(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && IsAsciiSpace(static_cast<unsigned char>(text[begin]))) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin && IsAsciiSpace(static_cast<unsigned char>(text[end - 1]))) {
    --end;
  }
  return std::string(text.substr(begin, end - begin));
}

bool HasForbiddenControl(std::string_view text, bool allow_bio_whitespace) {
  for (const char raw : text) {
    const auto c = static_cast<unsigned char>(raw);
    if (c == '\0') {
      return true;
    }
    if (allow_bio_whitespace && (c == '\n' || c == '\r' || c == '\t')) {
      continue;
    }
    if (std::iscntrl(c) != 0) {
      return true;
    }
  }
  return false;
}

}  // namespace

Result<Profile> MakeProfile(std::string_view display_name, std::string_view bio) {
  std::string normalized_name = TrimAscii(display_name);
  if (normalized_name.empty()) {
    return Result<Profile>::Err(Invalid("invalid profile", "display_name is required"));
  }
  if (normalized_name.size() > kMaxDisplayNameBytes) {
    return Result<Profile>::Err(
        Invalid("invalid profile", "display_name must be at most 64 bytes"));
  }
  if (HasForbiddenControl(normalized_name, false)) {
    return Result<Profile>::Err(
        Invalid("invalid profile", "display_name contains control characters"));
  }

  if (bio.size() > kMaxBioBytes) {
    return Result<Profile>::Err(Invalid("invalid profile", "bio must be at most 500 bytes"));
  }
  if (HasForbiddenControl(bio, true)) {
    return Result<Profile>::Err(Invalid("invalid profile", "bio contains control characters"));
  }

  Profile profile;
  profile.display_name = std::move(normalized_name);
  profile.bio = std::string(bio);
  return Result<Profile>::Ok(std::move(profile));
}

}  // namespace identity
}  // namespace imagenote
