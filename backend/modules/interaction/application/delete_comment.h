#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_DELETE_COMMENT_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_DELETE_COMMENT_H_

#include <cstdint>

#include "modules/interaction/ports/comment_repository.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class DeleteComment {
 public:
  explicit DeleteComment(ICommentRepository& repository);

  Status Execute(std::uint64_t comment_id, std::uint64_t author_user_id) const;

 private:
  ICommentRepository& repository_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_DELETE_COMMENT_H_
