#include "delivery/http/json_object.h"

#include <json2pb/rapidjson.h>

#include <utility>

namespace imagenote {

struct JsonObject::Impl {
  Impl() {
    document.SetObject();
  }

  butil::rapidjson::Document document;
};

JsonObject::JsonObject() : impl_(std::make_unique<Impl>()) {
}

JsonObject::~JsonObject() = default;

JsonObject::JsonObject(JsonObject&&) noexcept = default;

JsonObject& JsonObject::operator=(JsonObject&&) noexcept = default;

namespace {

butil::rapidjson::Value MakeKey(std::string_view key,
                                butil::rapidjson::Document::AllocatorType& allocator) {
  return butil::rapidjson::Value(key.data(), static_cast<butil::rapidjson::SizeType>(key.size()),
                                 allocator);
}

}  // namespace

void JsonObject::AddString(std::string_view key, std::string_view value) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value key_value = MakeKey(key, allocator);
  impl_->document.AddMember(
      key_value,
      butil::rapidjson::Value(value.data(), static_cast<butil::rapidjson::SizeType>(value.size()),
                              allocator),
      allocator);
}

void JsonObject::AddInt64(std::string_view key, int64_t value) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value key_value = MakeKey(key, allocator);
  impl_->document.AddMember(key_value, butil::rapidjson::Value(value), allocator);
}

void JsonObject::AddBool(std::string_view key, bool value) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value key_value = MakeKey(key, allocator);
  impl_->document.AddMember(key_value, butil::rapidjson::Value(value), allocator);
}

void JsonObject::AddNull(std::string_view key) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value key_value = MakeKey(key, allocator);
  impl_->document.AddMember(key_value, butil::rapidjson::Value(butil::rapidjson::kNullType),
                            allocator);
}

void JsonObject::AddObject(std::string_view key, const JsonObject& value) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value key_value = MakeKey(key, allocator);
  butil::rapidjson::Value nested(value.impl_->document, allocator);
  impl_->document.AddMember(key_value, nested, allocator);
}

void JsonObject::AddObjectArray(std::string_view key, const std::vector<JsonObject>& values) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value array(butil::rapidjson::kArrayType);
  for (const JsonObject& value : values) {
    butil::rapidjson::Value nested(value.impl_->document, allocator);
    array.PushBack(nested, allocator);
  }
  impl_->document.AddMember(MakeKey(key, allocator), array, allocator);
}

void JsonObject::AddInt64Array(std::string_view key, const std::vector<std::int64_t>& values) {
  auto& allocator = impl_->document.GetAllocator();
  butil::rapidjson::Value array(butil::rapidjson::kArrayType);
  for (const std::int64_t value : values) {
    array.PushBack(butil::rapidjson::Value(value), allocator);
  }
  impl_->document.AddMember(MakeKey(key, allocator), array, allocator);
}

std::string JsonObject::ToString() const {
  butil::rapidjson::StringBuffer buffer;
  butil::rapidjson::Writer<butil::rapidjson::StringBuffer> writer(buffer);
  impl_->document.Accept(writer);
  return std::string(buffer.GetString(), buffer.GetSize());
}

}  // namespace imagenote
