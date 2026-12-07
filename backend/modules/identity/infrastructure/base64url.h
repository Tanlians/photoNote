#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_BASE64URL_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_BASE64URL_H_

#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace identity {
namespace internal {

// URL-safe base64 without padding.
std::string EncodeBase64Url(std::string_view bytes);
Result<std::string> DecodeBase64Url(std::string_view text);

}  // namespace internal
}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_BASE64URL_H_
