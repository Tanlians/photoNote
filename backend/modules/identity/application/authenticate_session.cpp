#include "modules/identity/application/authenticate_session.h"

#include <string>
#include <string_view>
#include <utility>

#include "modules/identity/application/errors.h"

namespace imagenote {
namespace identity {
namespace {
constexpr std::size_t kMaxTokenBytes = 512;
}

AuthenticateSession::AuthenticateSession(ISessionRepository& sessions, ITokenGenerator& tokens,
                                         IClock& clock)
    : sessions_(sessions), tokens_(tokens), clock_(clock) {
}

Result<AuthenticatedSession> AuthenticateSession::Execute(std::string_view token) const {
  if (token.empty() || token.size() > kMaxTokenBytes) {
    return Result<AuthenticatedSession>::Err(internal::Unauthenticated());
  }

  auto hash = tokens_.Hash(token);
  if (!hash.ok()) {
    return Result<AuthenticatedSession>::Err(hash.error());
  }

  auto found = sessions_.FindByTokenHash(hash.value());
  if (!found.ok()) {
    return Result<AuthenticatedSession>::Err(found.error());
  }
  if (!found.value().has_value()) {
    return Result<AuthenticatedSession>::Err(internal::Unauthenticated());
  }

  const UserSession& session = *found.value();
  if (!session.IsActiveAt(clock_.Now())) {
    return Result<AuthenticatedSession>::Err(internal::Unauthenticated());
  }

  AuthenticatedSession result;
  result.user_id = session.user_id;
  result.session_id = session.id;
  result.expires_at = session.expires_at;
  return Result<AuthenticatedSession>::Ok(result);
}

}  // namespace identity
}  // namespace imagenote
