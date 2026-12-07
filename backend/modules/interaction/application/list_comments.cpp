#include "modules/interaction/application/list_comments.h"

#include <cstddef>
#include <string>

#include "shared/error.h"

namespace imagenote {
namespace interaction {
namespace {
Error Invalid(std::string detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", std::move(detail), ""};
}
}  // namespace

ListComments::ListComments(ICommentRepository& repository, INoteLookup& notes)
    : repository_(repository), notes_(notes) {
}

Result<std::vector<Comment>> ListComments::Execute(std::uint64_t note_id, std::size_t limit) const {
  if (limit == 0 || limit > 100) {
    return Result<std::vector<Comment>>::Err(Invalid("limit must be 1-100"));
  }
  auto exists = notes_.Exists(note_id);
  if (!exists.ok()) return Result<std::vector<Comment>>::Err(exists.error());
  if (!exists.value()) {
    return Result<std::vector<Comment>>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  return repository_.ListByNote(note_id, limit);
}

}  // namespace interaction
}  // namespace imagenote
