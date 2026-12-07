#include "delivery/http/query_string.h"

#include <cctype>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace {

constexpr std::size_t kMaxQueryBytes = 4096;

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid query string", std::move(detail), ""};
}

int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

Result<std::string> Decode(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '+') {
      out.push_back(' ');
    } else if (text[i] == '%') {
      if (i + 2 >= text.size()) {
        return Result<std::string>::Err(Invalid("truncated percent escape"));
      }
      const int high = HexDigit(text[i + 1]);
      const int low = HexDigit(text[i + 2]);
      if (high < 0 || low < 0) {
        return Result<std::string>::Err(Invalid("malformed percent escape"));
      }
      out.push_back(static_cast<char>((high << 4) | low));
      i += 2;
    } else {
      out.push_back(text[i]);
    }
  }
  return Result<std::string>::Ok(std::move(out));
}

}  // namespace

Result<std::map<std::string, std::string>> ParseQueryString(std::string_view query) {
  if (query.size() > kMaxQueryBytes) {
    return Result<std::map<std::string, std::string>>::Err(Invalid("query is too long"));
  }
  std::map<std::string, std::string> params;
  std::size_t start = 0;
  while (start < query.size()) {
    std::size_t end = query.find('&', start);
    if (end == std::string_view::npos) {
      end = query.size();
    }
    const std::string_view token = query.substr(start, end - start);
    if (!token.empty()) {
      const std::size_t equals = token.find('=');
      const std::string_view raw_key = token.substr(0, equals);
      const std::string_view raw_value =
          equals == std::string_view::npos ? std::string_view() : token.substr(equals + 1);
      auto key = Decode(raw_key);
      if (!key.ok()) return Result<std::map<std::string, std::string>>::Err(key.error());
      if (key.value().empty()) {
        return Result<std::map<std::string, std::string>>::Err(Invalid("empty query key"));
      }
      if (params.find(key.value()) != params.end()) {
        return Result<std::map<std::string, std::string>>::Err(Invalid("duplicate query key"));
      }
      auto value = Decode(raw_value);
      if (!value.ok()) return Result<std::map<std::string, std::string>>::Err(value.error());
      params.emplace(std::move(key).value(), std::move(value).value());
    }
    if (end == query.size()) break;
    start = end + 1;
  }
  return Result<std::map<std::string, std::string>>::Ok(std::move(params));
}

}  // namespace imagenote
