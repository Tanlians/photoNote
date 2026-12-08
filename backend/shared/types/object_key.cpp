#include "shared/types/object_key.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"
#include "shared/ports/random.h"

namespace imagenote {
namespace {

constexpr std::size_t kCoreLength = 34;
constexpr std::size_t kMaxExtensionLength = 8;
constexpr std::size_t kRandomByteCount = 16;

bool IsLowerHex(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

bool IsLowerAlphanumeric(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z');
}

bool IsValidExtension(std::string_view extension) {
  if (extension.empty() || extension.size() > kMaxExtensionLength) {
    return false;
  }
  for (const char c : extension) {
    if (!IsLowerAlphanumeric(c)) {
      return false;
    }
  }
  return true;
}

std::string HexEncode(std::string_view bytes) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  std::string encoded;
  encoded.reserve(bytes.size() * 2);
  for (const char byte : bytes) {
    const auto value = static_cast<unsigned char>(byte);
    encoded.push_back(kHexDigits[value >> 4]);
    encoded.push_back(kHexDigits[value & 0x0f]);
  }
  return encoded;
}

Error InvalidObjectKey(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid object key", std::move(detail), ""};
}

}  // namespace

Result<ObjectKey> ObjectKey::Parse(std::string_view text) {
  if (text.size() < kCoreLength || text.size() > kCoreLength + 1 + kMaxExtensionLength) {
    return Result<ObjectKey>::Err(InvalidObjectKey("unexpected key length"));
  }

  for (std::size_t i = 0; i < kCoreLength; ++i) {
    if (i == 2 || i == 5) {
      if (text[i] != '/') {
        return Result<ObjectKey>::Err(InvalidObjectKey("missing path separator"));
      }
      continue;
    }
    if (!IsLowerHex(text[i])) {
      return Result<ObjectKey>::Err(InvalidObjectKey("non-canonical character"));
    }
  }

  if (text.size() > kCoreLength) {
    if (text[kCoreLength] != '.') {
      return Result<ObjectKey>::Err(InvalidObjectKey("missing extension separator"));
    }
    if (!IsValidExtension(text.substr(kCoreLength + 1))) {
      return Result<ObjectKey>::Err(InvalidObjectKey("invalid extension"));
    }
  }

  return Result<ObjectKey>::Ok(ObjectKey(std::string(text)));
}

Result<ObjectKey> ObjectKey::Generate(IRandom& random, std::string_view extension) {
  if (!extension.empty() && !IsValidExtension(extension)) {
    return Result<ObjectKey>::Err(InvalidObjectKey("invalid extension"));
  }

  auto bytes = random.Bytes(kRandomByteCount);
  if (!bytes.ok()) {
    return Result<ObjectKey>::Err(bytes.error());
  }

  const std::string raw = std::move(bytes).value();
  if (raw.size() != kRandomByteCount) {
    return Result<ObjectKey>::Err(
        Error{ErrorCode::kInternal, "random source returned unexpected byte count", "", ""});
  }

  const std::string hex = HexEncode(raw);
  std::string key;
  key.reserve(kCoreLength + (extension.empty() ? 0 : 1 + extension.size()));
  key.append(hex, 0, 2);
  key.push_back('/');
  key.append(hex, 2, 2);
  key.push_back('/');
  key.append(hex, 4, 28);
  if (!extension.empty()) {
    key.push_back('.');
    key.append(extension);
  }
  return Parse(key);
}

}  // namespace imagenote
