#ifndef IMAGENOTE_PLATFORM_CRYPTO_OPENSSL_RANDOM_H_
#define IMAGENOTE_PLATFORM_CRYPTO_OPENSSL_RANDOM_H_

#include <cstddef>
#include <string>

#include "shared/ports/random.h"

namespace imagenote {

// IRandom backed by OpenSSL RAND_bytes.
class OpenSslRandom final : public IRandom {
 public:
  Result<std::string> Bytes(std::size_t count) override;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_CRYPTO_OPENSSL_RANDOM_H_
