#ifndef IMAGENOTE_DELIVERY_HTTP_JSON_READER_H_
#define IMAGENOTE_DELIVERY_HTTP_JSON_READER_H_

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shared/result.h"

namespace imagenote {

// Read-only JSON object parser for transport DTOs. The implementation uses
// brpc's vendored RapidJSON, but this header deliberately does not expose that
// dependency.
class JsonReader {
 public:
  // Requires a complete JSON object. Any malformed input, non-object root, or
  // non-UTF-8 payload returns kInvalidArgument.
  static Result<JsonReader> Parse(std::string_view json);

  ~JsonReader();

  JsonReader(JsonReader&&) noexcept;
  JsonReader& operator=(JsonReader&&) noexcept;

  JsonReader(const JsonReader&) = delete;
  JsonReader& operator=(const JsonReader&) = delete;

  bool Has(std::string_view key) const;

  // Missing or wrongly typed fields return kInvalidArgument with a safe
  // client-facing message. `detail` contains only the field name/reason.
  Result<std::string> GetString(std::string_view key) const;
  Result<std::uint64_t> GetUInt64(std::string_view key) const;
  Result<std::vector<std::uint64_t>> GetUInt64Array(std::string_view key) const;

 private:
  struct Impl;

  explicit JsonReader(std::unique_ptr<Impl> impl);

  std::unique_ptr<Impl> impl_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_JSON_READER_H_
