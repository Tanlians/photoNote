#include "modules/identity/infrastructure/mysql_mapping.h"

#include <cstdio>
#include <ctime>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace identity {
namespace internal {
namespace {

Error MappingError(std::string detail) {
  return Error{ErrorCode::kInternal, "database result mapping failed", std::move(detail), ""};
}

}  // namespace

std::string FormatUtc(std::chrono::system_clock::time_point time) {
  const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
  std::tm utc{};
  gmtime_r(&seconds, &utc);
  char buffer[32];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &utc);
  return std::string(buffer);
}

const MySqlField* FindField(const MySqlRow& row, std::string_view name) {
  for (const MySqlField& field : row.fields) {
    if (field.name == name) {
      return &field;
    }
  }
  return nullptr;
}

Result<std::string> StringField(const MySqlRow& row, std::string_view name) {
  const MySqlField* field = FindField(row, name);
  if (field == nullptr || field->is_null) {
    return Result<std::string>::Err(MappingError("missing or null field: " + std::string(name)));
  }
  return Result<std::string>::Ok(field->value);
}

Result<std::uint64_t> UInt64Field(const MySqlRow& row, std::string_view name) {
  auto text = StringField(row, name);
  if (!text.ok()) {
    return Result<std::uint64_t>::Err(text.error());
  }
  if (text.value().empty() || text.value()[0] == '-') {
    return Result<std::uint64_t>::Err(MappingError("invalid unsigned field: " + std::string(name)));
  }
  try {
    std::size_t consumed = 0;
    const auto value = std::stoull(text.value(), &consumed);
    if (consumed != text.value().size()) {
      return Result<std::uint64_t>::Err(
          MappingError("invalid unsigned field: " + std::string(name)));
    }
    return Result<std::uint64_t>::Ok(value);
  } catch (...) {
    return Result<std::uint64_t>::Err(MappingError("invalid unsigned field: " + std::string(name)));
  }
}

Result<std::chrono::system_clock::time_point> TimeField(const MySqlRow& row,
                                                        std::string_view name) {
  auto text = StringField(row, name);
  if (!text.ok()) {
    return Result<std::chrono::system_clock::time_point>::Err(text.error());
  }
  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  if (std::sscanf(text.value().c_str(), "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour, &minute,
                  &second) != 6) {
    return Result<std::chrono::system_clock::time_point>::Err(
        MappingError("invalid timestamp field: " + std::string(name)));
  }
  std::tm utc{};
  utc.tm_year = year - 1900;
  utc.tm_mon = month - 1;
  utc.tm_mday = day;
  utc.tm_hour = hour;
  utc.tm_min = minute;
  utc.tm_sec = second;
  const std::time_t seconds = timegm(&utc);
  if (seconds == static_cast<std::time_t>(-1)) {
    return Result<std::chrono::system_clock::time_point>::Err(
        MappingError("timestamp out of range: " + std::string(name)));
  }
  return Result<std::chrono::system_clock::time_point>::Ok(
      std::chrono::system_clock::from_time_t(seconds));
}

Result<std::optional<std::chrono::system_clock::time_point>> OptionalTimeField(
    const MySqlRow& row, std::string_view name) {
  const MySqlField* field = FindField(row, name);
  if (field == nullptr) {
    return Result<std::optional<std::chrono::system_clock::time_point>>::Err(
        MappingError("missing field: " + std::string(name)));
  }
  if (field->is_null) {
    return Result<std::optional<std::chrono::system_clock::time_point>>::Ok(std::nullopt);
  }
  auto parsed = TimeField(row, name);
  if (!parsed.ok()) {
    return Result<std::optional<std::chrono::system_clock::time_point>>::Err(parsed.error());
  }
  return Result<std::optional<std::chrono::system_clock::time_point>>::Ok(parsed.value());
}

}  // namespace internal
}  // namespace identity
}  // namespace imagenote
