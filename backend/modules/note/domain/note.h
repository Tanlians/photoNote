#ifndef IMAGENOTE_MODULES_NOTE_DOMAIN_NOTE_H_
#define IMAGENOTE_MODULES_NOTE_DOMAIN_NOTE_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shared/result.h"

namespace imagenote {
namespace note {

struct Note {
  std::uint64_t id = 0;
  std::uint64_t author_user_id = 0;
  std::string title;
  std::string content;
  std::uint64_t view_count = 0;
  std::chrono::system_clock::time_point created_at{};
  std::chrono::system_clock::time_point updated_at{};
};

struct NoteWithMedia {
  Note note;
  std::vector<std::uint64_t> media_ids;
};

enum class RankingSort {
  kLikes,
  kViews,
};

struct RankedNote {
  NoteWithMedia note;
  std::uint64_t like_count = 0;
  std::uint64_t comment_count = 0;
};

// Trims the title; requires 1-120 bytes and rejects control characters.
Result<std::string> NormalizeTitle(std::string_view title);

// Allows newlines/tabs/CR, rejects NUL and other control bytes, max 10,000
// bytes.
Status ValidateContent(std::string_view content);

// Preserves order, max 9, no zero/duplicate IDs.
Result<std::vector<std::uint64_t>> NormalizeMediaIds(const std::vector<std::uint64_t>& media_ids);

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_DOMAIN_NOTE_H_
