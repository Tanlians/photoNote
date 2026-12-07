#ifndef IMAGENOTE_MODULES_IDENTITY_PORTS_TOKEN_GENERATOR_H_
#define IMAGENOTE_MODULES_IDENTITY_PORTS_TOKEN_GENERATOR_H_

#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace identity {

struct TokenPair {
  std::string token;  // returned to the client once
  std::string hash;   // lowercase hex, persisted
};

class ITokenGenerator {
 public:
  virtual ~ITokenGenerator() = default;

  virtual Result<TokenPair> Generate() = 0;
  virtual Result<std::string> Hash(std::string_view token) = 0;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_PORTS_TOKEN_GENERATOR_H_
