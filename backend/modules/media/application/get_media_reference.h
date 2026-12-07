#ifndef IMAGENOTE_MODULES_MEDIA_APPLICATION_GET_MEDIA_REFERENCE_H_
#define IMAGENOTE_MODULES_MEDIA_APPLICATION_GET_MEDIA_REFERENCE_H_

#include <cstdint>
#include <optional>

#include "modules/media/ports/media_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

struct MediaReference {
  std::uint64_t id = 0;
  std::uint64_t owner_user_id = 0;
  bool active = false;
};

// Public query used by other modules (currently Note) to validate media
// ownership/state without depending on Media's repository internals.
class GetMediaReference {
 public:
  explicit GetMediaReference(IMediaRepository& repository);

  Result<std::optional<MediaReference>> Execute(std::uint64_t media_id) const;

 private:
  IMediaRepository& repository_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_APPLICATION_GET_MEDIA_REFERENCE_H_
