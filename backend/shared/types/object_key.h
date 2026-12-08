#ifndef IMAGENOTE_SHARED_TYPES_OBJECT_KEY_H_
#define IMAGENOTE_SHARED_TYPES_OBJECT_KEY_H_

#include <string>
#include <string_view>
#include <utility>

#include "shared/result.h"

namespace imagenote {

class IRandom;

// Validated relative object path in the canonical form
// [a-f0-9]{2}/[a-f0-9]{2}/[a-f0-9]{28}[.ext] (34–43 characters). It is
// derived from 16 random bytes: the first two pairs become directory shards
// and the remaining 28 hex characters become the filename. An optional
// lowercase alphanumeric extension lets Nginx/Vite infer the image MIME type.
// Only lowercase hex, lowercase alphanumeric extensions, dots and forward
// slashes are accepted, so path traversal cannot be represented.
class ObjectKey {
 public:
  static Result<ObjectKey> Parse(std::string_view text);
  static Result<ObjectKey> Generate(IRandom& random, std::string_view extension = {});

  const std::string& value() const {
    return value_;
  }

 private:
  explicit ObjectKey(std::string value) : value_(std::move(value)) {
  }

  std::string value_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_TYPES_OBJECT_KEY_H_
