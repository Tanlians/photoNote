#include "modules/identity/infrastructure/secure_token_generator.h"

#include <string>
#include <string_view>
#include <utility>

#include "modules/identity/infrastructure/base64url.h"
#include "platform/crypto/sha256.h"
#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error TokenError(std::string detail) {
  return Error{ErrorCode::kInternal, "token generation failed", std::move(detail), ""};
}

}  // namespace

SecureTokenGenerator::SecureTokenGenerator(IRandom& random, std::size_t token_bytes)
    : random_(random), token_bytes_(token_bytes) {
}

Result<TokenPair> SecureTokenGenerator::Generate() {
  if (token_bytes_ < 16 || token_bytes_ > 128) {
    return Result<TokenPair>::Err(TokenError("token size out of range"));
  }
  auto bytes = random_.Bytes(token_bytes_);
  if (!bytes.ok()) {
    return Result<TokenPair>::Err(bytes.error());
  }
  const std::string token = internal::EncodeBase64Url(bytes.value());
  auto hash = Hash(token);
  if (!hash.ok()) {
    return Result<TokenPair>::Err(hash.error());
  }
  TokenPair pair;
  pair.token = token;
  pair.hash = std::move(hash).value();
  return Result<TokenPair>::Ok(std::move(pair));
}

Result<std::string> SecureTokenGenerator::Hash(std::string_view token) {
  if (token.empty()) {
    return Result<std::string>::Err(TokenError("empty token"));
  }
  const std::string hash = Sha256Hex(token);
  if (hash.empty()) {
    return Result<std::string>::Err(TokenError("SHA-256 failed"));
  }
  return Result<std::string>::Ok(hash);
}

}  // namespace identity
}  // namespace imagenote
