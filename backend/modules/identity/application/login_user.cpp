#include "modules/identity/application/login_user.h"

#include <chrono>
#include <string>
#include <string_view>
#include <utility>

#include "modules/identity/application/errors.h"

namespace imagenote {
namespace identity {

LoginUser::LoginUser(IUserRepository& users, ISessionRepository& sessions, IPasswordHasher& hasher,
                     ITokenGenerator& tokens, IClock& clock, std::chrono::seconds session_ttl)
    : users_(users),
      sessions_(sessions),
      hasher_(hasher),
      tokens_(tokens),
      clock_(clock),
      session_ttl_(session_ttl) {
  auto dummy = hasher_.Hash("dummy-password-for-login-timing");
  if (dummy.ok()) {
    dummy_hash_ = std::move(dummy).value();
  }
}

Result<LoginUserResult> LoginUser::Execute(std::string_view username,
                                           std::string_view password) const {
  auto normalized = NormalizeUsername(username);
  if (!normalized.ok()) {
    return Result<LoginUserResult>::Err(internal::Unauthenticated());
  }

  auto found = users_.FindByUsername(normalized.value());
  if (!found.ok()) {
    return Result<LoginUserResult>::Err(found.error());
  }
  if (!found.value().has_value()) {
    if (!dummy_hash_.empty()) {
      auto ignored = hasher_.Verify(password, dummy_hash_);
      if (!ignored.ok()) {
        return Result<LoginUserResult>::Err(ignored.error());
      }
    }
    return Result<LoginUserResult>::Err(internal::Unauthenticated());
  }

  const User& user = *found.value();
  if (!IsActive(user)) {
    auto ignored = hasher_.Verify(password, user.password_hash);
    if (!ignored.ok()) {
      return Result<LoginUserResult>::Err(ignored.error());
    }
    return Result<LoginUserResult>::Err(internal::Unauthenticated());
  }

  auto verified = hasher_.Verify(password, user.password_hash);
  if (!verified.ok()) {
    return Result<LoginUserResult>::Err(verified.error());
  }
  if (!verified.value()) {
    return Result<LoginUserResult>::Err(internal::Unauthenticated());
  }

  auto generated = tokens_.Generate();
  if (!generated.ok()) {
    return Result<LoginUserResult>::Err(generated.error());
  }
  TokenPair token_pair = std::move(generated).value();

  const auto now = clock_.Now();
  UserSession session;
  session.user_id = user.id;
  session.token_hash = std::move(token_pair.hash);
  session.created_at = now;
  session.expires_at = now + session_ttl_;

  auto session_id = sessions_.Create(session);
  if (!session_id.ok()) {
    return Result<LoginUserResult>::Err(session_id.error());
  }

  LoginUserResult result;
  result.token = std::move(token_pair.token);
  result.expires_at = session.expires_at;
  result.user = ToPublicProfile(user);
  return Result<LoginUserResult>::Ok(std::move(result));
}

}  // namespace identity
}  // namespace imagenote
