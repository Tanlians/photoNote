#ifndef IMAGENOTE_MODULES_INTERACTION_APPLICATION_LIST_COMMENTS_H_
#define IMAGENOTE_MODULES_INTERACTION_APPLICATION_LIST_COMMENTS_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "modules/interaction/domain/comment.h"
#include "modules/interaction/ports/comment_repository.h"
#include "modules/interaction/ports/note_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class ListComments {
 public:
  ListComments(ICommentRepository& repository, INoteLookup& notes);

  Result<std::vector<Comment>> Execute(std::uint64_t note_id, std::size_t limit) const;

 private:
  ICommentRepository& repository_;
  INoteLookup& notes_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_APPLICATION_LIST_COMMENTS_H_
