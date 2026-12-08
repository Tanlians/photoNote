#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_CACHE_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_CACHE_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "shared/error.h"
#include "shared/ports/cache.h"
#include "shared/result.h"

namespace imagenote {

class FakeCache final : public ICache {
 public:
  Result<std::optional<std::string>> Get(std::string_view key) override {
    if (fail_) {
      return Result<std::optional<std::string>>::Err(Unavailable());
    }
    const auto it = values_.find(std::string(key));
    if (it == values_.end()) {
      return Result<std::optional<std::string>>::Ok(std::nullopt);
    }
    return Result<std::optional<std::string>>::Ok(it->second);
  }

  Status Set(std::string_view key, std::string_view value, std::chrono::seconds /*ttl*/) override {
    if (fail_) {
      return Status::Err(Unavailable());
    }
    values_[std::string(key)] = std::string(value);
    return Status::Ok();
  }

  Status Delete(std::string_view key) override {
    if (fail_) {
      return Status::Err(Unavailable());
    }
    values_.erase(std::string(key));
    counters_.erase(std::string(key));
    return Status::Ok();
  }

  Result<std::uint64_t> Increment(std::string_view key, std::chrono::seconds /*ttl*/) override {
    if (fail_) {
      return Result<std::uint64_t>::Err(Unavailable());
    }
    return Result<std::uint64_t>::Ok(++counters_[std::string(key)]);
  }

  Status Ping() override {
    return fail_ ? Status::Err(Unavailable()) : Status::Ok();
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

  std::uint64_t Count(std::string_view key) const {
    const auto it = counters_.find(std::string(key));
    return it == counters_.end() ? 0 : it->second;
  }

 private:
  static Error Unavailable() {
    return Error{ErrorCode::kUnavailable, "fake cache unavailable", "", ""};
  }

  std::map<std::string, std::string> values_;
  std::map<std::string, std::uint64_t> counters_;
  bool fail_ = false;
};

}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_CACHE_H_
