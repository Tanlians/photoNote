#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_RANDOM_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_RANDOM_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "shared/error.h"
#include "shared/ports/random.h"
#include "shared/result.h"

namespace imagenote {

// Deterministic IRandom implementation for tests. Each call returns bytes
// derived from an incrementing 64-bit counter, so consecutive calls with the
// same count never produce the same byte string.
class FakeRandom final : public IRandom {
 public:
  FakeRandom() = default;
  explicit FakeRandom(uint64_t start) : counter_(start) {
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

  Result<std::string> Bytes(std::size_t count) override {
    if (fail_) {
      return Result<std::string>::Err(
          Error{ErrorCode::kUnavailable, "fake random failure", "", ""});
    }

    std::string bytes(count, '\0');
    for (std::size_t i = 0; i < count; ++i) {
      bytes[i] = static_cast<char>((counter_ >> (8 * (i % 8))) & 0xff);
    }
    ++counter_;
    return Result<std::string>::Ok(std::move(bytes));
  }

 private:
  uint64_t counter_ = 0;
  bool fail_ = false;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_RANDOM_H_
