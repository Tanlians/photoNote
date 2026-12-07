#ifndef IMAGENOTE_MODULES_IDENTITY_PORTS_PASSWORD_HASHER_H_
#define IMAGENOTE_MODULES_IDENTITY_PORTS_PASSWORD_HASHER_H_

#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace identity {

class IPasswordHasher {
 public:
  virtual ~IPasswordHasher() = default;

  // Returns a self-describing, salted hash string.
  virtual Result<std::string> Hash(std::string_view password) = 0;

  // False means the password does not match or the stored hash is malformed.
  // Infrastructure failures are returned as errors.
  virtual Result<bool> Verify(std::string_view password, std::string_view encoded_hash) = 0;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_PORTS_PASSWORD_HASHER_H_
