#ifndef IMAGENOTE_DELIVERY_HTTP_JSON_OBJECT_H_
#define IMAGENOTE_DELIVERY_HTTP_JSON_OBJECT_H_

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace imagenote {

// Small, header-light JSON object builder. The implementation uses brpc's
// vendored RapidJSON (butil::rapidjson), but this header intentionally does not
// expose that dependency.
class JsonObject {
 public:
  JsonObject();
  ~JsonObject();

  JsonObject(JsonObject&&) noexcept;
  JsonObject& operator=(JsonObject&&) noexcept;

  JsonObject(const JsonObject&) = delete;
  JsonObject& operator=(const JsonObject&) = delete;

  void AddString(std::string_view key, std::string_view value);
  void AddInt64(std::string_view key, int64_t value);
  void AddBool(std::string_view key, bool value);
  void AddNull(std::string_view key);
  void AddObject(std::string_view key, const JsonObject& value);
  void AddObjectArray(std::string_view key, const std::vector<JsonObject>& values);
  void AddInt64Array(std::string_view key, const std::vector<std::int64_t>& values);

  std::string ToString() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_JSON_OBJECT_H_
