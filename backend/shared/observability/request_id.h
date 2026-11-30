#ifndef IMAGENOTE_SHARED_OBSERVABILITY_REQUEST_ID_H_
#define IMAGENOTE_SHARED_OBSERVABILITY_REQUEST_ID_H_

#include <string>
#include <string_view>

namespace imagenote {

class IRandom;

// Generates 32-character lowercase hex request IDs from 16 random bytes and
// validates inbound X-Request-ID values. Generate() returns an empty string
// when the random source fails; IsValid("") is false so callers can treat an
// empty result as a failure and substitute their own ID.
class RequestIdGenerator {
 public:
  explicit RequestIdGenerator(IRandom& random);

  std::string Generate();

  // Accepts 1-64 characters from [A-Za-z0-9._-].
  static bool IsValid(std::string_view candidate);

 private:
  IRandom& random_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_OBSERVABILITY_REQUEST_ID_H_
