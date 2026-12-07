#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_NOTE_LOOKUP_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_NOTE_LOOKUP_H_

#include <cstdint>
#include <set>

#include "modules/interaction/ports/note_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class FakeNoteLookup final : public INoteLookup {
 public:
  void Add(std::uint64_t note_id) {
    notes_.insert(note_id);
  }
  void Remove(std::uint64_t note_id) {
    notes_.erase(note_id);
  }

  Result<bool> Exists(std::uint64_t note_id) override {
    return Result<bool>::Ok(notes_.find(note_id) != notes_.end());
  }

 private:
  std::set<std::uint64_t> notes_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_NOTE_LOOKUP_H_
