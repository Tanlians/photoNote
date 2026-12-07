#include "modules/media/domain/image_format.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>

#include "shared/error.h"

namespace imagenote {
namespace media {
namespace {

bool StartsWith(std::string_view bytes, std::string_view prefix) {
  return bytes.size() >= prefix.size() && bytes.substr(0, prefix.size()) == prefix;
}

std::string_view BaseName(std::string_view filename) {
  const std::size_t slash = filename.find_last_of("/\\");
  return slash == std::string_view::npos ? filename : filename.substr(slash + 1);
}

std::string Lower(std::string_view text) {
  std::string out(text);
  for (char& c : out) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return out;
}

std::string_view BaseMime(std::string_view content_type) {
  const std::size_t semicolon = content_type.find(';');
  return content_type.substr(
      0, semicolon == std::string_view::npos ? std::string_view::npos : semicolon);
}

std::string ExtensionOf(std::string_view filename) {
  const std::string_view base = BaseName(filename);
  const std::size_t dot = base.rfind('.');
  if (dot == std::string_view::npos || dot + 1 == base.size()) {
    return {};
  }
  return Lower(base.substr(dot + 1));
}

}  // namespace

Result<ImageFormat> DetectImageFormat(std::string_view bytes) {
  if (StartsWith(bytes, "\xff\xd8\xff")) {
    return Result<ImageFormat>::Ok(ImageFormat::kJpeg);
  }
  if (StartsWith(bytes, "\x89PNG\r\n\x1a\n")) {
    return Result<ImageFormat>::Ok(ImageFormat::kPng);
  }
  if (StartsWith(bytes, "GIF87a") || StartsWith(bytes, "GIF89a")) {
    return Result<ImageFormat>::Ok(ImageFormat::kGif);
  }
  if (bytes.size() >= 12 && bytes.substr(0, 4) == "RIFF" && bytes.substr(8, 4) == "WEBP") {
    return Result<ImageFormat>::Ok(ImageFormat::kWebp);
  }
  return Result<ImageFormat>::Err(
      Error{ErrorCode::kInvalidArgument, "unsupported image", "unsupported image magic bytes", ""});
}

bool MatchesMimeType(ImageFormat format, std::string_view content_type) {
  return Lower(BaseMime(content_type)) == MimeTypeFor(format);
}

bool MatchesFilename(ImageFormat format, std::string_view filename) {
  const std::string extension = ExtensionOf(filename);
  if (extension.empty()) {
    return false;
  }
  if (format == ImageFormat::kJpeg) {
    return extension == "jpg" || extension == "jpeg";
  }
  return extension == ExtensionFor(format);
}

const char* MimeTypeFor(ImageFormat format) {
  switch (format) {
    case ImageFormat::kJpeg:
      return "image/jpeg";
    case ImageFormat::kPng:
      return "image/png";
    case ImageFormat::kGif:
      return "image/gif";
    case ImageFormat::kWebp:
      return "image/webp";
  }
  return "application/octet-stream";
}

const char* ExtensionFor(ImageFormat format) {
  switch (format) {
    case ImageFormat::kJpeg:
      return "jpg";
    case ImageFormat::kPng:
      return "png";
    case ImageFormat::kGif:
      return "gif";
    case ImageFormat::kWebp:
      return "webp";
  }
  return "";
}

}  // namespace media
}  // namespace imagenote
