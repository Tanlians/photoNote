#ifndef IMAGENOTE_MODULES_NOTE_DOMAIN_RANKING_CURSOR_H_
#define IMAGENOTE_MODULES_NOTE_DOMAIN_RANKING_CURSOR_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include "modules/note/domain/note.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct RankingCursor {
  RankingSort sort = RankingSort::kLikes;
  std::uint64_t score = 0;
  std::chrono::system_clock::time_point created_at{};
  std::uint64_t id = 0;
};

// Opaque API values are "<likes|views>:<score>:<unix_seconds>:<id>".
// Parsing is strict; callers must ensure the decoded sort matches the request.
Result<RankingCursor> DecodeRankingCursor(std::string_view text);
std::string EncodeRankingCursor(const RankingCursor& cursor);

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_DOMAIN_RANKING_CURSOR_H_
