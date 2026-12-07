#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_SECURE_TOKEN_GENERATOR_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_SECURE_TOKEN_GENERATOR_H_

#include <cstddef>
#include <string>
#include <string_view>

#include "modules/identity/ports/token_generator.h"
#include "shared/ports/random.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class SecureTokenGenerator final : public ITokenGenerator {
 public:
  SecureTokenGenerator(IRandom& random, std::size_t token_bytes);

  Result<TokenPair> Generate() override;
  Result<std::string> Hash(std::string_view token) override;

 private:
  IRandom& random_;
  std::size_t token_bytes_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_SECURE_TOKEN_GENERATOR_H_
