#ifndef IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_MAPPING_H_
#define IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_MAPPING_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "platform/mysql/mysql_types.h"
#include "shared/result.h"

namespace imagenote {
namespace identity {
namespace internal {

std::string FormatUtc(std::chrono::system_clock::time_point time);

const MySqlField* FindField(const MySqlRow& row, std::string_view name);
Result<std::string> StringField(const MySqlRow& row, std::string_view name);
Result<std::uint64_t> UInt64Field(const MySqlRow& row, std::string_view name);
Result<std::chrono::system_clock::time_point> TimeField(const MySqlRow& row, std::string_view name);
Result<std::optional<std::chrono::system_clock::time_point>> OptionalTimeField(
    const MySqlRow& row, std::string_view name);

}  // namespace internal
}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_INFRASTRUCTURE_MYSQL_MAPPING_H_
