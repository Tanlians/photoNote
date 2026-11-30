#ifndef IMAGENOTE_SHARED_ERROR_H_
#define IMAGENOTE_SHARED_ERROR_H_

#include <string>

namespace imagenote {

enum class ErrorCode : int {
  kOk = 0,
  kInvalidArgument = 1001,
  kUnauthenticated = 1002,
  kPermissionDenied = 1003,
  kNotFound = 1004,
  kConflict = 1005,
  kRateLimited = 1006,
  kResourceExhausted = 1007,
  kUnavailable = 1008,
  kInternal = 1009,
};

struct Error {
  ErrorCode code = ErrorCode::kInternal;
  // Safe to return to clients.
  std::string message;
  // Internal context only; must never be serialized into a response.
  std::string detail;
  std::string request_id;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_ERROR_H_
