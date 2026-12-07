#ifndef IMAGENOTE_MODULES_IDENTITY_DOMAIN_PROFILE_H_
#define IMAGENOTE_MODULES_IDENTITY_DOMAIN_PROFILE_H_

#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace identity {

// Human-facing profile data. Validation and normalization live here so the
// application and delivery layers do not duplicate business rules.
struct Profile {
  std::string display_name;
  std::string bio;
};

// Trims leading/trailing whitespace from display_name and rejects empty or
// overly long values. Bio may be empty and may contain newlines/tabs.
Result<Profile> MakeProfile(std::string_view display_name, std::string_view bio);

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_DOMAIN_PROFILE_H_
