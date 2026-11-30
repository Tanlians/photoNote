#include "platform/crypto/openssl_random.h"

#include <openssl/rand.h>

#include <climits>
#include <cstddef>
#include <string>
#include <utility>

#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {

Result<std::string> OpenSslRandom::Bytes(std::size_t count) {
  if (count == 0) {
    return Result<std::string>::Ok(std::string());
  }
  if (count > static_cast<std::size_t>(INT_MAX)) {
    return Result<std::string>::Err(
        Error{ErrorCode::kInvalidArgument, "random byte count is too large", "", ""});
  }

  std::string bytes(count, '\0');
  const int result =
      RAND_bytes(reinterpret_cast<unsigned char*>(bytes.data()), static_cast<int>(count));
  if (result != 1) {
    return Result<std::string>::Err(
        Error{ErrorCode::kInternal, "secure random generation failed", "", ""});
  }
  return Result<std::string>::Ok(std::move(bytes));
}

}  // namespace imagenote
