#ifndef IMAGENOTE_MODULES_INTERACTION_PORTS_NOTE_LOOKUP_H_
#define IMAGENOTE_MODULES_INTERACTION_PORTS_NOTE_LOOKUP_H_

#include <cstdint>

#include "shared/result.h"

namespace imagenote {
namespace interaction {

class INoteLookup {
 public:
  virtual ~INoteLookup() = default;

  virtual Result<bool> Exists(std::uint64_t note_id) = 0;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_PORTS_NOTE_LOOKUP_H_
