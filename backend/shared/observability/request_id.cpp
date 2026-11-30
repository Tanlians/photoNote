#include "shared/observability/request_id.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "shared/ports/random.h"

namespace imagenote {
namespace {

constexpr std::size_t kRandomByteCount = 16;
constexpr std::size_t kMaxRequestIdLength = 64;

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

bool IsHeaderSafeCharacter(char c) {
  const bool is_alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  const bool is_digit = c >= '0' && c <= '9';
  return is_alpha || is_digit || c == '.' || c == '_' || c == '-';
}

}  // namespace

RequestIdGenerator::RequestIdGenerator(IRandom& random) : random_(random) {
}

std::string RequestIdGenerator::Generate() {
  auto bytes = random_.Bytes(kRandomByteCount);
  if (!bytes.ok()) {
    return {};
  }

  const std::string raw = std::move(bytes).value();
  if (raw.size() != kRandomByteCount) {
    return {};
  }
  return HexEncode(raw);
}

bool RequestIdGenerator::IsValid(std::string_view candidate) {
  if (candidate.empty() || candidate.size() > kMaxRequestIdLength) {
    return false;
  }
  for (const char c : candidate) {
    if (!IsHeaderSafeCharacter(c)) {
      return false;
    }
  }
  return true;
}

}  // namespace imagenote
