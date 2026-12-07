#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_LIKE_REPOSITORY_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_LIKE_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <set>
#include <utility>

#include "modules/interaction/ports/like_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class FakeLikeRepository final : public ILikeRepository {
 public:
  Status Add(std::uint64_t user_id, std::uint64_t note_id,
             std::chrono::system_clock::time_point /*created_at*/) override {
    likes_.insert({user_id, note_id});
    return Status::Ok();
  }

  Status Remove(std::uint64_t user_id, std::uint64_t note_id) override {
    likes_.erase({user_id, note_id});
    return Status::Ok();
  }

  Result<std::uint64_t> Count(std::uint64_t note_id) override {
    std::uint64_t count = 0;
    for (const auto& like : likes_) {
      if (like.second == note_id) ++count;
    }
    return Result<std::uint64_t>::Ok(count);
  }

  Result<bool> IsLiked(std::uint64_t user_id, std::uint64_t note_id) override {
    return Result<bool>::Ok(likes_.find({user_id, note_id}) != likes_.end());
  }

  std::size_t size() const {
    return likes_.size();
  }

 private:
  std::set<std::pair<std::uint64_t, std::uint64_t>> likes_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_LIKE_REPOSITORY_H_
