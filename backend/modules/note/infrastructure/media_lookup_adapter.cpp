#include "modules/note/infrastructure/media_lookup_adapter.h"

#include <cstdint>
#include <optional>
#include <utility>

namespace imagenote {
namespace note {

MediaLookupAdapter::MediaLookupAdapter(media::GetMediaReference& query) : query_(query) {
}

Result<std::optional<MediaReference>> MediaLookupAdapter::Find(std::uint64_t media_id) {
  auto found = query_.Execute(media_id);
  if (!found.ok()) {
    return Result<std::optional<MediaReference>>::Err(found.error());
  }
  if (!found.value().has_value()) {
    return Result<std::optional<MediaReference>>::Ok(std::nullopt);
  }
  MediaReference reference;
  reference.id = found.value()->id;
  reference.owner_user_id = found.value()->owner_user_id;
  reference.active = found.value()->active;
  return Result<std::optional<MediaReference>>::Ok(std::move(reference));
}

}  // namespace note
}  // namespace imagenote
