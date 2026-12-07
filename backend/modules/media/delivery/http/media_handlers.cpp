#include "modules/media/delivery/http/media_handlers.h"

#include <charconv>
#include <cstdint>
#include <string>
#include <system_error>
#include <utility>

#include "delivery/http/json_response.h"
#include "modules/media/delivery/http/media_dto.h"
#include "shared/error.h"

namespace imagenote {
namespace media {
namespace {

Error Unauthenticated() {
  return Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""};
}

Error Invalid(const char* detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", detail, ""};
}

Status Success(const JsonObject& data, const HttpRequestContext& request, HttpResponse& response,
               int status = 200) {
  response.status = status;
  response.body = JsonResponse::Success(data, request.request_id);
  return Status::Ok();
}

Result<std::uint64_t> MediaId(const HttpRequestContext& request) {
  const auto it = request.path_params.find("media_id");
  if (it == request.path_params.end() || it->second.empty()) {
    return Result<std::uint64_t>::Err(Invalid("missing media id"));
  }
  std::uint64_t value = 0;
  const char* begin = it->second.data();
  const char* end = begin + it->second.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end || value == 0) {
    return Result<std::uint64_t>::Err(Invalid("invalid media id"));
  }
  return Result<std::uint64_t>::Ok(value);
}

}  // namespace

MediaHandlers::MediaHandlers(UploadImage& upload, GetImage& get, DeleteImage& remove)
    : upload_(upload), get_(get), remove_(remove) {
}

Status MediaHandlers::Upload(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) {
    return Status::Err(Unauthenticated());
  }
  auto file = ParseImageUpload(request);
  if (!file.ok()) {
    return Status::Err(file.error());
  }
  UploadedImageDto parsed = std::move(file).value();
  UploadImageRequest upload_request;
  upload_request.owner_user_id = request.user_id.value();
  upload_request.filename = std::move(parsed.filename);
  upload_request.content_type = std::move(parsed.content_type);
  upload_request.bytes = std::move(parsed.bytes);

  auto image = upload_.Execute(upload_request);
  if (!image.ok()) {
    return Status::Err(image.error());
  }
  JsonObject data;
  data.AddObject("image", MediaJson(image.value()));
  return Success(data, request, response, 201);
}

Status MediaHandlers::Get(const HttpRequestContext& request, HttpResponse& response) const {
  auto media_id = MediaId(request);
  if (!media_id.ok()) {
    return Status::Err(media_id.error());
  }
  auto image = get_.Execute(media_id.value());
  if (!image.ok()) {
    return Status::Err(image.error());
  }
  JsonObject data;
  data.AddObject("image", MediaJson(image.value()));
  return Success(data, request, response);
}

Status MediaHandlers::Delete(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) {
    return Status::Err(Unauthenticated());
  }
  auto media_id = MediaId(request);
  if (!media_id.ok()) {
    return Status::Err(media_id.error());
  }
  const Status removed = remove_.Execute(media_id.value(), request.user_id.value());
  if (!removed.ok()) {
    return removed;
  }
  JsonObject data;
  return Success(data, request, response);
}

}  // namespace media
}  // namespace imagenote
