#ifndef IMAGENOTE_MODULES_NOTE_DOMAIN_NOTE_CURSOR_H_
#define IMAGENOTE_MODULES_NOTE_DOMAIN_NOTE_CURSOR_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace note {

struct NoteCursor {
  std::chrono::system_clock::time_point created_at{};
  std::uint64_t id = 0;
};

// Opaque API values are "<unix_seconds>:<id>"; validation is strict.
Result<NoteCursor> DecodeNoteCursor(std::string_view text);
std::string EncodeNoteCursor(const NoteCursor& cursor);

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_DOMAIN_NOTE_CURSOR_H_
