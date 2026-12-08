#ifndef IMAGENOTE_MODULES_MEDIA_PORTS_CONTENT_HASHER_H_
#define IMAGENOTE_MODULES_MEDIA_PORTS_CONTENT_HASHER_H_

#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace media {

class IContentHasher {
 public:
  virtual ~IContentHasher() = default;

  // Returns a lowercase hex SHA-256 digest.
  virtual Result<std::string> Sha256(std::string_view bytes) = 0;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_PORTS_CONTENT_HASHER_H_
