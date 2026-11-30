#ifndef IMAGENOTE_PLATFORM_MYSQL_MYSQL_ERROR_MAPPER_H_
#define IMAGENOTE_PLATFORM_MYSQL_MYSQL_ERROR_MAPPER_H_

#include <cstdint>

#include "shared/error.h"

namespace imagenote {

// Maps a MySQL server error code to a safe Error. The public message never
// contains SQL text, parameter values, or credentials; detail contains only
// the numeric code.
Error MapMySqlError(uint16_t errcode);

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_MYSQL_MYSQL_ERROR_MAPPER_H_
