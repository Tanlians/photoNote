#include "modules/media/application/upload_image.h"

#include <cstdint>
#include <string>
#include <utility>

#include "modules/media/domain/image_format.h"
#include "shared/error.h"
#include "shared/types/object_key.h"

namespace imagenote {
namespace media {
namespace {

Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid image", std::move(detail), ""};
}

std::string BaseName(std::string filename) {
  const std::size_t slash = filename.find_last_of("/\\");
  if (slash != std::string::npos) {
    filename.erase(0, slash + 1);
  }
  return filename;
}

bool ValidFilename(const std::string& filename) {
  if (filename.empty() || filename.size() > 255) {
    return false;
  }
  for (const char raw : filename) {
    const auto c = static_cast<unsigned char>(raw);
    if (c == '\0' || c == '/' || c == '\\' || c < 0x20) {
      return false;
    }
  }
  return true;
}

MediaView ViewFor(const MediaObject& object, const std::string& url) {
  MediaView view;
  view.id = object.id;
  view.url = url;
  view.mime_type = object.mime_type;
  view.size_bytes = object.size_bytes;
  view.created_at = object.created_at;
  return view;
}

}  // namespace

UploadImage::UploadImage(IMediaRepository& repository, IMediaStorage& storage,
                         IContentHasher& hasher, IRandom& random, IClock& clock,
                         std::uint64_t max_bytes)
    : repository_(repository),
      storage_(storage),
      hasher_(hasher),
      random_(random),
      clock_(clock),
      max_bytes_(max_bytes) {
}

Result<MediaView> UploadImage::Execute(const UploadImageRequest& request) const {
  if (request.owner_user_id == 0) {
    return Result<MediaView>::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  if (request.bytes.empty()) {
    return Result<MediaView>::Err(Invalid("empty image"));
  }
  if (request.bytes.size() > max_bytes_) {
    return Result<MediaView>::Err(Invalid("image exceeds the configured size limit"));
  }
  const std::string filename = BaseName(request.filename);
  if (!ValidFilename(filename)) {
    return Result<MediaView>::Err(Invalid("invalid filename"));
  }

  auto format = DetectImageFormat(request.bytes);
  if (!format.ok()) {
    return Result<MediaView>::Err(format.error());
  }
  if (!MatchesMimeType(format.value(), request.content_type)) {
    return Result<MediaView>::Err(Invalid("content type does not match image bytes"));
  }
  if (!MatchesFilename(format.value(), filename)) {
    return Result<MediaView>::Err(Invalid("filename extension does not match image bytes"));
  }

  auto sha256 = hasher_.Sha256(request.bytes);
  if (!sha256.ok()) {
    return Result<MediaView>::Err(sha256.error());
  }

  auto key = ObjectKey::Generate(random_, ExtensionFor(format.value()));
  if (!key.ok()) {
    return Result<MediaView>::Err(key.error());
  }
  auto stored = storage_.Put(key.value(), request.bytes);
  if (!stored.ok()) {
    return Result<MediaView>::Err(stored.error());
  }

  const auto now = clock_.Now();
  MediaObject object;
  object.owner_user_id = request.owner_user_id;
  object.object_key = key.value();
  object.mime_type = MimeTypeFor(format.value());
  object.original_filename = filename;
  object.size_bytes = static_cast<std::uint64_t>(request.bytes.size());
  object.sha256 = std::move(sha256).value();
  object.storage_schema_version = 2;
  object.status = MediaStatus::kActive;
  object.created_at = now;
  object.updated_at = now;

  auto id = repository_.Create(object);
  if (!id.ok()) {
    // The filesystem and MySQL cannot share a transaction. Remove the just
    // written object so a failed metadata insert does not leave a reachable
    // orphan (a crash can still leave one for later cleanup).
    (void)storage_.Delete(key.value());
    return Result<MediaView>::Err(id.error());
  }
  object.id = id.value();
  return Result<MediaView>::Ok(ViewFor(object, stored.value().url));
}

}  // namespace media
}  // namespace imagenote
