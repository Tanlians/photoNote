#include "platform/logging/redaction.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace imagenote {
namespace {

constexpr std::string_view kSensitiveKeys[] = {
    "password", "token",      "access_token", "refresh_token", "authorization",
    "cookie",   "set-cookie", "secret",       "session",
};

char HexDigit(unsigned int value) {
  constexpr char kDigits[] = "0123456789abcdef";
  return kDigits[value & 0x0f];
}

std::string AsciiLower(std::string_view text) {
  std::string lower(text);
  for (char& c : lower) {
    if (c >= 'A' && c <= 'Z') {
      c = static_cast<char>(c - 'A' + 'a');
    }
  }
  return lower;
}

}  // namespace

bool IsSensitiveKey(std::string_view key) {
  const std::string lower_key = AsciiLower(key);
  for (const std::string_view candidate : kSensitiveKeys) {
    if (lower_key == candidate) {
      return true;
    }
  }
  return false;
}

std::string EscapeLogValue(std::string_view value) {
  std::string escaped;
  escaped.reserve(value.size());
  for (const char raw_byte : value) {
    const auto byte = static_cast<unsigned char>(raw_byte);
    switch (byte) {
      case '\\':
        escaped += "\\\\";
        break;
      case '\n':
        escaped += "\\n";
        break;
      case '\r':
        escaped += "\\r";
        break;
      case '\t':
        escaped += "\\t";
        break;
      default:
        if (byte < 0x20 || byte == 0x7f) {
          escaped += "\\x";
          escaped.push_back(HexDigit(byte >> 4));
          escaped.push_back(HexDigit(byte));
        } else {
          escaped.push_back(raw_byte);
        }
        break;
    }
  }
  return escaped;
}

std::string RedactValue(std::string_view key, std::string_view value) {
  if (IsSensitiveKey(key)) {
    return "***";
  }
  return EscapeLogValue(value);
}

}  // namespace imagenote
