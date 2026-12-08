#include "modules/media/infrastructure/openssl_content_hasher.h"

#include <string>
#include <string_view>

#include "platform/crypto/sha256.h"
#include "shared/error.h"

namespace imagenote {
namespace media {

Result<std::string> OpenSslContentHasher::Sha256(std::string_view bytes) {
  const std::string digest = Sha256Hex(bytes);
  if (digest.empty()) {
    return Result<std::string>::Err(
        Error{ErrorCode::kInternal, "content hash failed", "SHA-256 unavailable", ""});
  }
  return Result<std::string>::Ok(digest);
}

}  // namespace media
}  // namespace imagenote
