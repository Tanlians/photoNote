#include "modules/media/application/get_image.h"

#include <cstdint>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace media {
namespace {

Error NotFound() {
  return Error{ErrorCode::kNotFound, "image not found", "", ""};
}

}  // namespace

GetImage::GetImage(IMediaRepository& repository, IMediaStorage& storage)
    : repository_(repository), storage_(storage) {
}

Result<MediaView> GetImage::Execute(std::uint64_t media_id) const {
  if (media_id == 0) {
    return Result<MediaView>::Err(Error{ErrorCode::kInvalidArgument, "invalid image id", "", ""});
  }
  auto found = repository_.FindById(media_id);
  if (!found.ok()) {
    return Result<MediaView>::Err(found.error());
  }
  if (!found.value().has_value() || found.value()->status != MediaStatus::kActive ||
      !found.value()->object_key.has_value()) {
    return Result<MediaView>::Err(NotFound());
  }
  const MediaObject& object = *found.value();
  MediaView view;
  view.id = object.id;
  view.url = storage_.PublicUrl(*object.object_key);
  view.mime_type = object.mime_type;
  view.size_bytes = object.size_bytes;
  view.created_at = object.created_at;
  return Result<MediaView>::Ok(std::move(view));
}

}  // namespace media
}  // namespace imagenote
