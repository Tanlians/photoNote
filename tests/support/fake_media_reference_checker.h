#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_REFERENCE_CHECKER_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_REFERENCE_CHECKER_H_

#include <cstdint>

#include "modules/media/ports/media_reference_checker.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class FakeMediaReferenceChecker final : public IMediaReferenceChecker {
 public:
  Result<bool> IsReferenced(std::uint64_t /*media_id*/) override {
    if (fail_) {
      return Result<bool>::Err(
          Error{ErrorCode::kUnavailable, "fake reference checker unavailable", "", ""});
    }
    return Result<bool>::Ok(referenced_);
  }

  void SetReferenced(bool referenced) {
    referenced_ = referenced;
  }
  void SetFail(bool fail) {
    fail_ = fail;
  }

 private:
  bool referenced_ = false;
  bool fail_ = false;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_REFERENCE_CHECKER_H_
