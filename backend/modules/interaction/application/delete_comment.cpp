#include "modules/interaction/application/delete_comment.h"

#include <cstdint>

#include "shared/error.h"

namespace imagenote {
namespace interaction {

DeleteComment::DeleteComment(ICommentRepository& repository) : repository_(repository) {
}

Status DeleteComment::Execute(std::uint64_t comment_id, std::uint64_t author_user_id) const {
  if (comment_id == 0 || author_user_id == 0) {
    return Status::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto found = repository_.FindById(comment_id);
  if (!found.ok()) return Status::Err(found.error());
  if (!found.value().has_value()) {
    return Status::Err(Error{ErrorCode::kNotFound, "comment not found", "", ""});
  }
  if (found.value()->author_user_id != author_user_id) {
    return Status::Err(Error{ErrorCode::kPermissionDenied, "forbidden", "", ""});
  }
  return repository_.Delete(comment_id);
}

}  // namespace interaction
}  // namespace imagenote
