#include "delivery/http/json_reader.h"

#include <json2pb/rapidjson.h>

#include <string>
#include <utility>
#include <vector>

#include "shared/error.h"

namespace imagenote {
namespace {

Error InvalidBody(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", std::move(detail), ""};
}

Error FieldError(std::string_view key, std::string detail) {
  return InvalidBody("field '" + std::string(key) + "' " + std::move(detail));
}

}  // namespace

struct JsonReader::Impl {
  butil::rapidjson::Document document;
};

JsonReader::JsonReader(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {
}

JsonReader::~JsonReader() = default;

JsonReader::JsonReader(JsonReader&&) noexcept = default;

JsonReader& JsonReader::operator=(JsonReader&&) noexcept = default;

Result<JsonReader> JsonReader::Parse(std::string_view json) {
  if (json.find('\0') != std::string_view::npos) {
    return Result<JsonReader>::Err(InvalidBody("body must not contain NUL bytes"));
  }
  auto impl = std::make_unique<Impl>();
  const std::string text(json);
  impl->document.Parse(text.c_str());
  if (impl->document.HasParseError()) {
    return Result<JsonReader>::Err(InvalidBody("body must be valid JSON"));
  }
  if (!impl->document.IsObject()) {
    return Result<JsonReader>::Err(InvalidBody("body must be a JSON object"));
  }
  return Result<JsonReader>::Ok(JsonReader(std::move(impl)));
}

namespace {

template <typename Document>
auto FindMember(const Document& document, std::string_view key) -> decltype(document.MemberEnd()) {
  const std::string text(key);
  return document.FindMember(text.c_str());
}

}  // namespace

bool JsonReader::Has(std::string_view key) const {
  return FindMember(impl_->document, key) != impl_->document.MemberEnd();
}

Result<std::string> JsonReader::GetString(std::string_view key) const {
  const auto it = FindMember(impl_->document, key);
  if (it == impl_->document.MemberEnd()) {
    return Result<std::string>::Err(FieldError(key, "is required"));
  }
  if (!it->value.IsString()) {
    return Result<std::string>::Err(FieldError(key, "must be a string"));
  }
  return Result<std::string>::Ok(std::string(it->value.GetString(), it->value.GetStringLength()));
}

Result<std::uint64_t> JsonReader::GetUInt64(std::string_view key) const {
  const auto it = FindMember(impl_->document, key);
  if (it == impl_->document.MemberEnd()) {
    return Result<std::uint64_t>::Err(FieldError(key, "is required"));
  }
  if (it->value.IsUint64()) {
    return Result<std::uint64_t>::Ok(it->value.GetUint64());
  }
  if (it->value.IsInt64() && it->value.GetInt64() >= 0) {
    return Result<std::uint64_t>::Ok(static_cast<std::uint64_t>(it->value.GetInt64()));
  }
  return Result<std::uint64_t>::Err(FieldError(key, "must be a non-negative integer"));
}

Result<std::vector<std::uint64_t>> JsonReader::GetUInt64Array(std::string_view key) const {
  const auto it = FindMember(impl_->document, key);
  if (it == impl_->document.MemberEnd()) {
    return Result<std::vector<std::uint64_t>>::Err(FieldError(key, "is required"));
  }
  if (!it->value.IsArray()) {
    return Result<std::vector<std::uint64_t>>::Err(FieldError(key, "must be an array"));
  }
  if (it->value.Size() > 64) {
    return Result<std::vector<std::uint64_t>>::Err(FieldError(key, "has too many items"));
  }
  std::vector<std::uint64_t> values;
  values.reserve(it->value.Size());
  for (auto item = it->value.Begin(); item != it->value.End(); ++item) {
    if (item->IsUint64()) {
      values.push_back(item->GetUint64());
    } else if (item->IsInt64() && item->GetInt64() >= 0) {
      values.push_back(static_cast<std::uint64_t>(item->GetInt64()));
    } else {
      return Result<std::vector<std::uint64_t>>::Err(
          FieldError(key, "must contain non-negative integers"));
    }
  }
  return Result<std::vector<std::uint64_t>>::Ok(std::move(values));
}

}  // namespace imagenote
