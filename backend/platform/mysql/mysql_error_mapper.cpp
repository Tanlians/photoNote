#include "platform/mysql/mysql_error_mapper.h"

#include <string>
#include <utility>

namespace imagenote {

Error MapMySqlError(uint16_t errcode) {
  ErrorCode code = ErrorCode::kInternal;
  const char* message = "database error";

  switch (errcode) {
    case 1062:
      code = ErrorCode::kConflict;
      message = "conflict";
      break;
    case 2006:
    case 2013:
    case 1205:
    case 1213:
      code = ErrorCode::kUnavailable;
      message = "database unavailable";
      break;
    case 1045:
      code = ErrorCode::kInternal;
      message = "database authentication failed";
      break;
    default:
      break;
  }

  return Error{code, message, "mysql errcode=" + std::to_string(errcode), ""};
}

}  // namespace imagenote
