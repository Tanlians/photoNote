#ifndef IMAGENOTE_MODULES_INTERACTION_DOMAIN_COMMENT_H_
#define IMAGENOTE_MODULES_INTERACTION_DOMAIN_COMMENT_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace interaction {

struct Comment {
  std::uint64_t id = 0;
  std::uint64_t note_id = 0;
  std::uint64_t author_user_id = 0;
  std::string content;
  std::chrono::system_clock::time_point created_at{};
};

// Trims surrounding whitespace; 1-1000 bytes; allows newlines/tabs/CR and
// rejects other control bytes.
Result<std::string> NormalizeCommentContent(std::string_view content);

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_DOMAIN_COMMENT_H_
