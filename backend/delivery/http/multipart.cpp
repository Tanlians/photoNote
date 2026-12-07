#include "delivery/http/multipart.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shared/error.h"

namespace imagenote {
namespace {

constexpr std::size_t kMaxParts = 16;
constexpr std::size_t kMaxHeaderBytes = 8192;
constexpr std::size_t kMaxHeaderCount = 16;
constexpr std::size_t kMaxBoundaryBytes = 70;

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid multipart request", std::move(detail), ""};
}

std::string_view Trim(std::string_view text) {
  std::size_t begin = 0;
  while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
    ++begin;
  }
  std::size_t end = text.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
    --end;
  }
  return text.substr(begin, end - begin);
}

bool EqualsIgnoreCase(std::string_view lhs, std::string_view rhs) {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(lhs[i])) !=
        std::tolower(static_cast<unsigned char>(rhs[i]))) {
      return false;
    }
  }
  return true;
}

std::string Lower(std::string_view text) {
  std::string out(text);
  for (char& c : out) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return out;
}

std::string Unquote(std::string_view text) {
  if (text.size() < 2 || text.front() != '"' || text.back() != '"') {
    return std::string(text);
  }
  std::string out;
  out.reserve(text.size() - 2);
  for (std::size_t i = 1; i + 1 < text.size(); ++i) {
    if (text[i] == '\\' && i + 2 < text.size()) {
      ++i;
    }
    out.push_back(text[i]);
  }
  return out;
}

Result<std::string> BoundaryFromContentType(std::string_view content_type) {
  std::size_t start = 0;
  bool first = true;
  while (start <= content_type.size()) {
    const std::size_t semicolon = content_type.find(';', start);
    const std::string_view token = Trim(content_type.substr(
        start, semicolon == std::string_view::npos ? std::string_view::npos : semicolon - start));
    if (first) {
      if (!EqualsIgnoreCase(token, "multipart/form-data")) {
        return Result<std::string>::Err(Invalid("expected multipart/form-data"));
      }
      first = false;
    } else if (!token.empty()) {
      const std::size_t equals = token.find('=');
      if (equals == std::string_view::npos) {
        return Result<std::string>::Err(Invalid("malformed multipart parameter"));
      }
      const std::string_view key = Trim(token.substr(0, equals));
      if (EqualsIgnoreCase(key, "boundary")) {
        const std::string boundary = Unquote(Trim(token.substr(equals + 1)));
        if (boundary.empty() || boundary.size() > kMaxBoundaryBytes) {
          return Result<std::string>::Err(Invalid("invalid multipart boundary"));
        }
        for (const char c : boundary) {
          const auto byte = static_cast<unsigned char>(c);
          if (std::iscntrl(byte) != 0 || std::isspace(byte) != 0) {
            return Result<std::string>::Err(Invalid("invalid multipart boundary"));
          }
        }
        return Result<std::string>::Ok(boundary);
      }
    }
    if (semicolon == std::string_view::npos) {
      break;
    }
    start = semicolon + 1;
  }
  return Result<std::string>::Err(Invalid("missing multipart boundary"));
}

Result<std::map<std::string, std::string>> ParseHeaders(std::string_view block) {
  std::map<std::string, std::string> headers;
  if (block.size() > kMaxHeaderBytes) {
    return Result<std::map<std::string, std::string>>::Err(Invalid("multipart headers too large"));
  }
  std::size_t start = 0;
  while (start <= block.size()) {
    const std::size_t end = block.find("\r\n", start);
    const std::string_view line = Trim(
        block.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
    if (!line.empty()) {
      if (headers.size() >= kMaxHeaderCount) {
        return Result<std::map<std::string, std::string>>::Err(
            Invalid("too many multipart headers"));
      }
      const std::size_t colon = line.find(':');
      if (colon == std::string_view::npos) {
        return Result<std::map<std::string, std::string>>::Err(
            Invalid("malformed multipart header"));
      }
      const std::string key = Lower(Trim(line.substr(0, colon)));
      if (key.empty() || headers.find(key) != headers.end()) {
        return Result<std::map<std::string, std::string>>::Err(
            Invalid("duplicate or empty multipart header"));
      }
      headers.emplace(key, std::string(Trim(line.substr(colon + 1))));
    }
    if (end == std::string_view::npos) {
      break;
    }
    start = end + 2;
  }
  return Result<std::map<std::string, std::string>>::Ok(std::move(headers));
}

void ParseDispositionParameters(std::string_view value, MultipartPart* part) {
  std::size_t start = 0;
  bool first = true;
  while (start <= value.size()) {
    const std::size_t semicolon = value.find(';', start);
    const std::string_view token = Trim(value.substr(
        start, semicolon == std::string_view::npos ? std::string_view::npos : semicolon - start));
    if (first) {
      first = false;
    } else if (!token.empty()) {
      const std::size_t equals = token.find('=');
      if (equals != std::string_view::npos) {
        const std::string_view key = Trim(token.substr(0, equals));
        const std::string parameter = Unquote(Trim(token.substr(equals + 1)));
        if (EqualsIgnoreCase(key, "name")) {
          part->name = parameter;
        } else if (EqualsIgnoreCase(key, "filename")) {
          part->filename = parameter;
        }
      }
    }
    if (semicolon == std::string_view::npos) {
      break;
    }
    start = semicolon + 1;
  }
}

}  // namespace

Result<std::vector<MultipartPart>> ParseMultipartFormData(std::string_view content_type,
                                                          std::string_view body) {
  auto boundary = BoundaryFromContentType(content_type);
  if (!boundary.ok()) {
    return Result<std::vector<MultipartPart>>::Err(boundary.error());
  }
  const std::string delimiter = "--" + boundary.value();
  std::size_t position = body.find(delimiter);
  if (position == std::string_view::npos) {
    return Result<std::vector<MultipartPart>>::Err(Invalid("multipart boundary not found"));
  }
  position += delimiter.size();

  std::vector<MultipartPart> parts;
  for (;;) {
    if (body.substr(position, 2) == "--") {
      position += 2;
      if (position < body.size() && body.substr(position, 2) != "\r\n") {
        return Result<std::vector<MultipartPart>>::Err(Invalid("malformed multipart terminator"));
      }
      break;
    }
    if (body.substr(position, 2) != "\r\n") {
      return Result<std::vector<MultipartPart>>::Err(Invalid("malformed multipart delimiter"));
    }
    position += 2;
    if (parts.size() >= kMaxParts) {
      return Result<std::vector<MultipartPart>>::Err(Invalid("too many multipart parts"));
    }

    const std::size_t header_end = body.find("\r\n\r\n", position);
    if (header_end == std::string_view::npos) {
      return Result<std::vector<MultipartPart>>::Err(
          Invalid("missing multipart header terminator"));
    }
    auto headers = ParseHeaders(body.substr(position, header_end - position));
    if (!headers.ok()) {
      return Result<std::vector<MultipartPart>>::Err(headers.error());
    }
    const std::size_t data_start = header_end + 4;
    const std::string separator = "\r\n" + delimiter;
    const std::size_t next = body.find(separator, data_start);
    if (next == std::string_view::npos) {
      return Result<std::vector<MultipartPart>>::Err(Invalid("unterminated multipart part"));
    }

    MultipartPart part;
    const auto disposition = headers.value().find("content-disposition");
    if (disposition != headers.value().end()) {
      ParseDispositionParameters(disposition->second, &part);
    }
    const auto part_type = headers.value().find("content-type");
    if (part_type != headers.value().end()) {
      part.content_type = part_type->second;
    }
    part.data = std::string(body.substr(data_start, next - data_start));
    parts.push_back(std::move(part));
    position = next + separator.size();
  }

  return Result<std::vector<MultipartPart>>::Ok(std::move(parts));
}

}  // namespace imagenote
