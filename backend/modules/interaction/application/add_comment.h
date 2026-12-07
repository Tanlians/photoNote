#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_ADD_COMMENT_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_ADD_COMMENT_H_

#include <cstdint>
#include <string>

#include "modules/interaction/domain/comment.h"
#include "modules/interaction/ports/comment_repository.h"
#include "modules/interaction/ports/note_lookup.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

struct AddCommentRequest {
  std::uint64_t note_id = 0;
  std::uint64_t author_user_id = 0;
  std::string content;
};

class AddComment {
 public:
  AddComment(ICommentRepository& repository, INoteLookup& notes, IClock& clock);

  Result<Comment> Execute(const AddCommentRequest& request) const;

 private:
  ICommentRepository& repository_;
  INoteLookup& notes_;
  IClock& clock_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_ADD_COMMENT_H_
