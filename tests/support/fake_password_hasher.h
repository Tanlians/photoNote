#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_PASSWORD_HASHER_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_PASSWORD_HASHER_H_

#include <string>
#include <string_view>

#include "modules/identity/ports/password_hasher.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class FakePasswordHasher final : public IPasswordHasher {
 public:
  Result<std::string> Hash(std::string_view password) override {
    if (fail_) {
      return Result<std::string>::Err(
          Error{ErrorCode::kUnavailable, "fake hasher unavailable", "", ""});
    }
    return Result<std::string>::Ok("fake:" + std::string(password));
  }

  Result<bool> Verify(std::string_view password, std::string_view encoded_hash) override {
    if (fail_) {
      return Result<bool>::Err(Error{ErrorCode::kUnavailable, "fake hasher unavailable", "", ""});
    }
    return Result<bool>::Ok(encoded_hash == "fake:" + std::string(password));
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

 private:
  bool fail_ = false;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_PASSWORD_HASHER_H_
