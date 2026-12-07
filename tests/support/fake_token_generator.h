#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_TOKEN_GENERATOR_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_TOKEN_GENERATOR_H_

#include <string>
#include <string_view>

#include "modules/identity/ports/token_generator.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class FakeTokenGenerator final : public ITokenGenerator {
 public:
  Result<TokenPair> Generate() override {
    if (fail_) {
      return Result<TokenPair>::Err(
          Error{ErrorCode::kUnavailable, "fake token generator unavailable", "", ""});
    }
    ++counter_;
    TokenPair pair;
    pair.token = "token-" + std::to_string(counter_);
    pair.hash = Hash(pair.token).value();
    return Result<TokenPair>::Ok(std::move(pair));
  }

  Result<std::string> Hash(std::string_view token) override {
    if (fail_) {
      return Result<std::string>::Err(
          Error{ErrorCode::kUnavailable, "fake token generator unavailable", "", ""});
    }
    return Result<std::string>::Ok("fake-token-hash:" + std::string(token));
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

 private:
  int counter_ = 0;
  bool fail_ = false;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_TOKEN_GENERATOR_H_
