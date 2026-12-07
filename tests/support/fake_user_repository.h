#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_USER_REPOSITORY_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_USER_REPOSITORY_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "modules/identity/domain/profile.h"
#include "modules/identity/domain/user.h"
#include "modules/identity/ports/user_repository.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class FakeUserRepository final : public IUserRepository {
 public:
  Result<std::uint64_t> Create(const User& user) override {
    if (fail_) {
      return Result<std::uint64_t>::Err(
          Error{ErrorCode::kUnavailable, "fake user storage unavailable", "", ""});
    }
    for (const User& existing : users_) {
      if (existing.username == user.username) {
        return Result<std::uint64_t>::Err(
            Error{ErrorCode::kConflict, "username already exists", "", ""});
      }
    }
    User stored = user;
    stored.id = ++next_id_;
    users_.push_back(std::move(stored));
    return Result<std::uint64_t>::Ok(users_.back().id);
  }

  Result<std::optional<User>> FindByUsername(std::string_view username) override {
    if (fail_) {
      return Result<std::optional<User>>::Err(
          Error{ErrorCode::kUnavailable, "fake user storage unavailable", "", ""});
    }
    for (const User& user : users_) {
      if (user.username == username) {
        return Result<std::optional<User>>::Ok(user);
      }
    }
    return Result<std::optional<User>>::Ok(std::nullopt);
  }

  Result<std::optional<User>> FindById(std::uint64_t user_id) override {
    if (fail_) {
      return Result<std::optional<User>>::Err(
          Error{ErrorCode::kUnavailable, "fake user storage unavailable", "", ""});
    }
    for (const User& user : users_) {
      if (user.id == user_id) {
        return Result<std::optional<User>>::Ok(user);
      }
    }
    return Result<std::optional<User>>::Ok(std::nullopt);
  }

  Status UpdateProfile(std::uint64_t user_id, const Profile& profile,
                       std::chrono::system_clock::time_point updated_at) override {
    if (fail_) {
      return Status::Err(Error{ErrorCode::kUnavailable, "fake user storage unavailable", "", ""});
    }
    for (User& user : users_) {
      if (user.id == user_id) {
        user.profile = profile;
        user.updated_at = updated_at;
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "user not found", "", ""});
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

  const std::vector<User>& Users() const {
    return users_;
  }

 private:
  std::vector<User> users_;
  std::uint64_t next_id_ = 0;
  bool fail_ = false;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_USER_REPOSITORY_H_
