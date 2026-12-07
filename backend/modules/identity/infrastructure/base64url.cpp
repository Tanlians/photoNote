#include "modules/identity/infrastructure/base64url.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace internal {
namespace {

constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

int DecodeChar(char c) {
  if (c >= 'A' && c <= 'Z') {
    return c - 'A';
  }
  if (c >= 'a' && c <= 'z') {
    return c - 'a' + 26;
  }
  if (c >= '0' && c <= '9') {
    return c - '0' + 52;
  }
  if (c == '-') {
    return 62;
  }
  if (c == '_') {
    return 63;
  }
  return -1;
}

Error InvalidBase64(std::string detail) {
  return Error{ErrorCode::kInternal, "invalid encoded value", std::move(detail), ""};
}

}  // namespace

std::string EncodeBase64Url(std::string_view bytes) {
  std::string out;
  out.reserve((bytes.size() * 4 + 2) / 3);
  std::size_t i = 0;
  while (i + 3 <= bytes.size()) {
    const auto a = static_cast<unsigned char>(bytes[i]);
    const auto b = static_cast<unsigned char>(bytes[i + 1]);
    const auto c = static_cast<unsigned char>(bytes[i + 2]);
    const unsigned int value = (static_cast<unsigned int>(a) << 16) |
                               (static_cast<unsigned int>(b) << 8) | static_cast<unsigned int>(c);
    out.push_back(kAlphabet[(value >> 18) & 0x3f]);
    out.push_back(kAlphabet[(value >> 12) & 0x3f]);
    out.push_back(kAlphabet[(value >> 6) & 0x3f]);
    out.push_back(kAlphabet[value & 0x3f]);
    i += 3;
  }
  const std::size_t remaining = bytes.size() - i;
  if (remaining == 1) {
    const auto a = static_cast<unsigned char>(bytes[i]);
    const unsigned int value = static_cast<unsigned int>(a) << 16;
    out.push_back(kAlphabet[(value >> 18) & 0x3f]);
    out.push_back(kAlphabet[(value >> 12) & 0x3f]);
  } else if (remaining == 2) {
    const auto a = static_cast<unsigned char>(bytes[i]);
    const auto b = static_cast<unsigned char>(bytes[i + 1]);
    const unsigned int value =
        (static_cast<unsigned int>(a) << 16) | (static_cast<unsigned int>(b) << 8);
    out.push_back(kAlphabet[(value >> 18) & 0x3f]);
    out.push_back(kAlphabet[(value >> 12) & 0x3f]);
    out.push_back(kAlphabet[(value >> 6) & 0x3f]);
  }
  return out;
}

Result<std::string> DecodeBase64Url(std::string_view text) {
  if (text.size() % 4 == 1) {
    return Result<std::string>::Err(InvalidBase64("invalid base64url length"));
  }
  std::string out;
  out.reserve((text.size() * 3) / 4);
  std::size_t i = 0;
  while (i + 4 <= text.size()) {
    const int a = DecodeChar(text[i]);
    const int b = DecodeChar(text[i + 1]);
    const int c = DecodeChar(text[i + 2]);
    const int d = DecodeChar(text[i + 3]);
    if (a < 0 || b < 0 || c < 0 || d < 0) {
      return Result<std::string>::Err(InvalidBase64("invalid base64url character"));
    }
    const unsigned int value = (static_cast<unsigned int>(a) << 18) |
                               (static_cast<unsigned int>(b) << 12) |
                               (static_cast<unsigned int>(c) << 6) | static_cast<unsigned int>(d);
    out.push_back(static_cast<char>((value >> 16) & 0xff));
    out.push_back(static_cast<char>((value >> 8) & 0xff));
    out.push_back(static_cast<char>(value & 0xff));
    i += 4;
  }
  const std::size_t remaining = text.size() - i;
  if (remaining == 2) {
    const int a = DecodeChar(text[i]);
    const int b = DecodeChar(text[i + 1]);
    if (a < 0 || b < 0) {
      return Result<std::string>::Err(InvalidBase64("invalid base64url character"));
    }
    const unsigned int value =
        (static_cast<unsigned int>(a) << 18) | (static_cast<unsigned int>(b) << 12);
    out.push_back(static_cast<char>((value >> 16) & 0xff));
  } else if (remaining == 3) {
    const int a = DecodeChar(text[i]);
    const int b = DecodeChar(text[i + 1]);
    const int c = DecodeChar(text[i + 2]);
    if (a < 0 || b < 0 || c < 0) {
      return Result<std::string>::Err(InvalidBase64("invalid base64url character"));
    }
    const unsigned int value = (static_cast<unsigned int>(a) << 18) |
                               (static_cast<unsigned int>(b) << 12) |
                               (static_cast<unsigned int>(c) << 6);
    out.push_back(static_cast<char>((value >> 16) & 0xff));
    out.push_back(static_cast<char>((value >> 8) & 0xff));
  }
  return Result<std::string>::Ok(std::move(out));
}

}  // namespace internal
}  // namespace identity
}  // namespace imagenote
