#include "modules/interaction/infrastructure/note_lookup_adapter.h"

#include <cstdint>

namespace imagenote {
namespace interaction {

NoteLookupAdapter::NoteLookupAdapter(note::GetNoteReference& query) : query_(query) {
}

Result<bool> NoteLookupAdapter::Exists(std::uint64_t note_id) {
  auto found = query_.Execute(note_id);
  if (!found.ok()) return Result<bool>::Err(found.error());
  return Result<bool>::Ok(found.value().has_value());
}

}  // namespace interaction
}  // namespace imagenote
