#ifndef IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MEDIA_LOOKUP_ADAPTER_H_
#define IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MEDIA_LOOKUP_ADAPTER_H_

#include <cstdint>
#include <optional>

#include "modules/media/application/get_media_reference.h"
#include "modules/note/ports/media_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

// Adapts Media's public application query to Note's lookup port.
class MediaLookupAdapter final : public IMediaLookup {
 public:
  explicit MediaLookupAdapter(media::GetMediaReference& query);

  Result<std::optional<MediaReference>> Find(std::uint64_t media_id) override;

 private:
  media::GetMediaReference& query_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MEDIA_LOOKUP_ADAPTER_H_
