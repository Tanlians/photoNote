#ifndef IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_NOTE_LOOKUP_ADAPTER_H_
#define IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_NOTE_LOOKUP_ADAPTER_H_

#include <cstdint>

#include "modules/interaction/ports/note_lookup.h"
#include "modules/note/application/get_note_reference.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class NoteLookupAdapter final : public INoteLookup {
 public:
  explicit NoteLookupAdapter(note::GetNoteReference& query);

  Result<bool> Exists(std::uint64_t note_id) override;

 private:
  note::GetNoteReference& query_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_NOTE_LOOKUP_ADAPTER_H_
