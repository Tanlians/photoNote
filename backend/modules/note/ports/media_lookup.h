#ifndef IMAGENOTE_MODULES_NOTE_PORTS_MEDIA_LOOKUP_H_
#define IMAGENOTE_MODULES_NOTE_PORTS_MEDIA_LOOKUP_H_

#include <cstdint>
#include <optional>

#include "shared/result.h"

namespace imagenote {
namespace note {

struct MediaReference {
  std::uint64_t id = 0;
  std::uint64_t owner_user_id = 0;
  bool active = false;
};

// Public query port implemented from the Media application facade. Note code
// does not access Media repository internals.
class IMediaLookup {
 public:
  virtual ~IMediaLookup() = default;

  virtual Result<std::optional<MediaReference>> Find(std::uint64_t media_id) = 0;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_PORTS_MEDIA_LOOKUP_H_
