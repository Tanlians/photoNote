#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_OPENSSL_PASSWORD_HASHER_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_OPENSSL_PASSWORD_HASHER_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "modules/identity/ports/password_hasher.h"
#include "platform/executor/task_executor.h"
#include "shared/ports/random.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

// PBKDF2-HMAC-SHA256 password hasher. The CPU-bound derivation runs on the
// supplied bounded executor; the calling bthread is suspended by
// TaskExecutor::RunAndWait rather than blocking a bthread worker.
class OpenSslPasswordHasher final : public IPasswordHasher {
 public:
  OpenSslPasswordHasher(TaskExecutor& executor, IRandom& random, std::uint32_t iterations);

  Result<std::string> Hash(std::string_view password) override;
  Result<bool> Verify(std::string_view password, std::string_view encoded_hash) override;

 private:
  TaskExecutor& executor_;
  IRandom& random_;
  std::uint32_t iterations_;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_OPENSSL_PASSWORD_HASHER_H_
