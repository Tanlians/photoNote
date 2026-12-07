#include "modules/media/application/get_media_reference.h"

#include <cstdint>
#include <optional>
#include <utility>

namespace imagenote {
namespace media {

GetMediaReference::GetMediaReference(IMediaRepository& repository) : repository_(repository) {
}

Result<std::optional<MediaReference>> GetMediaReference::Execute(std::uint64_t media_id) const {
  auto found = repository_.FindById(media_id);
  if (!found.ok()) {
    return Result<std::optional<MediaReference>>::Err(found.error());
  }
  if (!found.value().has_value()) {
    return Result<std::optional<MediaReference>>::Ok(std::nullopt);
  }
  MediaReference reference;
  reference.id = found.value()->id;
  reference.owner_user_id = found.value()->owner_user_id;
  reference.active = found.value()->status == MediaStatus::kActive;
  return Result<std::optional<MediaReference>>::Ok(std::move(reference));
}

}  // namespace media
}  // namespace imagenote
