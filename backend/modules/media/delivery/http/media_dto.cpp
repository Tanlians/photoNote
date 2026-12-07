#include "modules/media/delivery/http/media_dto.h"

#include <chrono>
#include <ctime>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "delivery/http/multipart.h"
#include "shared/error.h"

namespace imagenote {
namespace media {
namespace {

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", std::move(detail), ""};
}

std::string FormatApiTime(std::chrono::system_clock::time_point time) {
  const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
  std::tm utc{};
  gmtime_r(&seconds, &utc);
  char buffer[32];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
  return std::string(buffer);
}

}  // namespace

Result<UploadedImageDto> ParseImageUpload(const HttpRequestContext& request) {
  const auto content_type = request.headers.find("content-type");
  if (content_type == request.headers.end()) {
    return Result<UploadedImageDto>::Err(Invalid("missing content-type"));
  }
  if (request.body.empty()) {
    return Result<UploadedImageDto>::Err(Invalid("empty multipart body"));
  }
  auto parts = ParseMultipartFormData(content_type->second, request.body);
  if (!parts.ok()) {
    return Result<UploadedImageDto>::Err(parts.error());
  }

  const MultipartPart* file = nullptr;
  for (const MultipartPart& part : parts.value()) {
    if (part.name != "file") {
      continue;
    }
    if (file != nullptr) {
      return Result<UploadedImageDto>::Err(Invalid("multiple file parts"));
    }
    file = &part;
  }
  if (file == nullptr) {
    return Result<UploadedImageDto>::Err(Invalid("missing file part"));
  }
  if (file->filename.empty() || file->data.empty()) {
    return Result<UploadedImageDto>::Err(Invalid("empty file"));
  }
  if (file->content_type.empty()) {
    return Result<UploadedImageDto>::Err(Invalid("missing file content-type"));
  }

  UploadedImageDto dto;
  dto.filename = file->filename;
  dto.content_type = file->content_type;
  dto.bytes = file->data;
  return Result<UploadedImageDto>::Ok(std::move(dto));
}

JsonObject MediaJson(const MediaView& image) {
  JsonObject object;
  object.AddInt64("id", static_cast<std::int64_t>(image.id));
  object.AddString("url", image.url);
  object.AddString("mime_type", image.mime_type);
  object.AddInt64("size_bytes", static_cast<std::int64_t>(image.size_bytes));
  object.AddString("created_at", FormatApiTime(image.created_at));
  return object;
}

}  // namespace media
}  // namespace imagenote
