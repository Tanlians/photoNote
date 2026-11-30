#ifndef IMAGENOTE_PLATFORM_CRYPTO_SHA256_H_
#define IMAGENOTE_PLATFORM_CRYPTO_SHA256_H_

#include <string>
#include <string_view>

namespace imagenote {

// Returns the lowercase hex SHA-256 digest of `data`, or an empty string if
// OpenSSL cannot initialize the digest context.
std::string Sha256Hex(std::string_view data);

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_CRYPTO_SHA256_H_
