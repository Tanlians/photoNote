#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_SESSION_REPOSITORY_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_SESSION_REPOSITORY_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "modules/identity/domain/user_session.h"
#include "modules/identity/ports/session_repository.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {

class FakeSessionRepository final : public ISessionRepository {
 public:
  Result<std::uint64_t> Create(const UserSession& session) override {
    if (fail_) {
      return Result<std::uint64_t>::Err(
          Error{ErrorCode::kUnavailable, "fake session storage unavailable", "", ""});
    }
    UserSession stored = session;
    stored.id = ++next_id_;
    sessions_.push_back(std::move(stored));
    return Result<std::uint64_t>::Ok(sessions_.back().id);
  }

  Result<std::optional<UserSession>> FindByTokenHash(std::string_view token_hash) override {
    if (fail_) {
      return Result<std::optional<UserSession>>::Err(
          Error{ErrorCode::kUnavailable, "fake session storage unavailable", "", ""});
    }
    for (const UserSession& session : sessions_) {
      if (session.token_hash == token_hash) {
        return Result<std::optional<UserSession>>::Ok(session);
      }
    }
    return Result<std::optional<UserSession>>::Ok(std::nullopt);
  }

  Status Revoke(std::uint64_t session_id,
                std::chrono::system_clock::time_point revoked_at) override {
    if (fail_) {
      return Status::Err(
          Error{ErrorCode::kUnavailable, "fake session storage unavailable", "", ""});
    }
    for (UserSession& session : sessions_) {
      if (session.id == session_id) {
        if (!session.revoked_at.has_value()) {
          session.revoked_at = revoked_at;
        }
        return Status::Ok();
      }
    }
    return Status::Ok();
  }

  Result<std::uint64_t> DeleteExpired(std::chrono::system_clock::time_point now) override {
    if (fail_) {
      return Result<std::uint64_t>::Err(
          Error{ErrorCode::kUnavailable, "fake session storage unavailable", "", ""});
    }
    std::uint64_t removed = 0;
    for (auto it = sessions_.begin(); it != sessions_.end();) {
      if (it->expires_at <= now) {
        it = sessions_.erase(it);
        ++removed;
      } else {
        ++it;
      }
    }
    return Result<std::uint64_t>::Ok(removed);
  }

  void SetFail(bool fail) {
    fail_ = fail;
  }

  const std::vector<UserSession>& Sessions() const {
    return sessions_;
  }

 private:
  std::vector<UserSession> sessions_;
  std::uint64_t next_id_ = 0;
  bool fail_ = false;
};

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_SESSION_REPOSITORY_H_
