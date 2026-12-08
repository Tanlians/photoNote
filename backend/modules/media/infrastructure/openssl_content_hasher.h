#ifndef IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_OPENSSL_CONTENT_HASHER_H_
#define IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_OPENSSL_CONTENT_HASHER_H_

#include <string>
#include <string_view>

#include "modules/media/ports/content_hasher.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class OpenSslContentHasher final : public IContentHasher {
 public:
  Result<std::string> Sha256(std::string_view bytes) override;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_OPENSSL_CONTENT_HASHER_H_
