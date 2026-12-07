#ifndef IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REFERENCE_CHECKER_H_
#define IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REFERENCE_CHECKER_H_

#include <cstdint>

#include "shared/result.h"

namespace imagenote {
namespace media {

// Implemented by the Note module. Media must not be deleted while referenced.
class IMediaReferenceChecker {
 public:
  virtual ~IMediaReferenceChecker() = default;

  virtual Result<bool> IsReferenced(std::uint64_t media_id) = 0;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REFERENCE_CHECKER_H_
