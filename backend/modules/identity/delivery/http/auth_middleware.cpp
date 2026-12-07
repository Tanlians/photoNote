#include "modules/identity/delivery/http/auth_middleware.h"

#include <cctype>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace {

Error Unauthenticated() {
  return Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""};
}

bool EqualsIgnoreCase(std::string_view lhs, std::string_view rhs) {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(lhs[i])) !=
        std::tolower(static_cast<unsigned char>(rhs[i]))) {
      return false;
    }
  }
  return true;
}

Result<std::string> ExtractBearer(const HttpRequestContext& request) {
  const auto header = request.headers.find("authorization");
  if (header == request.headers.end()) {
    return Result<std::string>::Err(Unauthenticated());
  }
  const std::string_view value(header->second);
  const std::size_t space = value.find(' ');
  if (space == std::string_view::npos || !EqualsIgnoreCase(value.substr(0, space), "Bearer")) {
    return Result<std::string>::Err(Unauthenticated());
  }
  std::size_t begin = space;
  while (begin < value.size() && value[begin] == ' ') {
    ++begin;
  }
  if (begin == value.size()) {
    return Result<std::string>::Err(Unauthenticated());
  }
  return Result<std::string>::Ok(std::string(value.substr(begin)));
}

}  // namespace

AuthMiddleware MakeAuthMiddleware(AuthenticateSession& authenticate) {
  return [&authenticate](HttpRequestContext& request) -> Status {
    auto token = ExtractBearer(request);
    if (!token.ok()) {
      return Status::Err(token.error());
    }
    auto session = authenticate.Execute(token.value());
    if (!session.ok()) {
      if (session.error().code == ErrorCode::kUnauthenticated) {
        return Status::Err(Unauthenticated());
      }
      return Status::Err(session.error());
    }
    request.user_id = session.value().user_id;
    request.session_id = session.value().session_id;
    return Status::Ok();
  };
}

}  // namespace identity
}  // namespace imagenote
