#ifndef IMAGENOTE_MODULES_IDENTITY_APPLICATION_ERRORS_H_
#define IMAGENOTE_MODULES_IDENTITY_APPLICATION_ERRORS_H_

#include <string>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace internal {

inline Error ErrorWith(ErrorCode code, std::string message, std::string detail = {}) {
  return Error{code, std::move(message), std::move(detail), ""};
}

inline Error Invalid(std::string detail = {}) {
  return ErrorWith(ErrorCode::kInvalidArgument, "invalid request", std::move(detail));
}

inline Error Unauthenticated(std::string detail = {}) {
  return ErrorWith(ErrorCode::kUnauthenticated, "invalid credentials", std::move(detail));
}

inline Error NotFound(std::string detail = {}) {
  return ErrorWith(ErrorCode::kNotFound, "not found", std::move(detail));
}

}  // namespace internal
}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_APPLICATION_ERRORS_H_
