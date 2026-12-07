#include "modules/interaction/application/add_comment.h"

#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace interaction {

AddComment::AddComment(ICommentRepository& repository, INoteLookup& notes, IClock& clock)
    : repository_(repository), notes_(notes), clock_(clock) {
}

Result<Comment> AddComment::Execute(const AddCommentRequest& request) const {
  if (request.author_user_id == 0) {
    return Result<Comment>::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  }
  auto exists = notes_.Exists(request.note_id);
  if (!exists.ok()) return Result<Comment>::Err(exists.error());
  if (!exists.value()) {
    return Result<Comment>::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }
  auto content = NormalizeCommentContent(request.content);
  if (!content.ok()) return Result<Comment>::Err(content.error());

  Comment comment;
  comment.note_id = request.note_id;
  comment.author_user_id = request.author_user_id;
  comment.content = std::move(content).value();
  comment.created_at = clock_.Now();
  auto id = repository_.Create(comment);
  if (!id.ok()) return Result<Comment>::Err(id.error());
  comment.id = id.value();
  return Result<Comment>::Ok(std::move(comment));
}

}  // namespace interaction
}  // namespace imagenote
