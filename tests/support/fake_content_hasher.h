#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_CONTENT_HASHER_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_CONTENT_HASHER_H_

#include <string>
#include <string_view>

#include "modules/media/ports/content_hasher.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class FakeContentHasher final : public IContentHasher {
 public:
  Result<std::string> Sha256(std::string_view bytes) override {
    if (fail_) {
      return Result<std::string>::Err(
          Error{ErrorCode::kUnavailable, "fake hasher unavailable", "", ""});
    }
    return Result<std::string>::Ok("sha256:" + std::string(bytes));
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

 private:
  bool fail_ = false;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_CONTENT_HASHER_H_
