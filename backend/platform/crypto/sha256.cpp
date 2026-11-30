#include "platform/crypto/sha256.h"

#include <openssl/evp.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace imagenote {
namespace {

using EvpMdCtxPtr = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;

std::string HexEncode(const unsigned char* bytes, std::size_t size) {
  constexpr char kDigits[] = "0123456789abcdef";
  std::string encoded;
  encoded.reserve(size * 2);
  for (std::size_t i = 0; i < size; ++i) {
    encoded.push_back(kDigits[bytes[i] >> 4]);
    encoded.push_back(kDigits[bytes[i] & 0x0f]);
  }
  return encoded;
}

}  // namespace

std::string Sha256Hex(std::string_view data) {
  EvpMdCtxPtr context(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
  if (!context) {
    return {};
  }
  if (EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1) {
    return {};
  }
  if (!data.empty() && EVP_DigestUpdate(context.get(), data.data(), data.size()) != 1) {
    return {};
  }

  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned int digest_length = 0;
  if (EVP_DigestFinal_ex(context.get(), digest, &digest_length) != 1) {
    return {};
  }
  return HexEncode(digest, digest_length);
}

}  // namespace imagenote
