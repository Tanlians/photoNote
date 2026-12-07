#ifndef IMAGENOTE_MODULES_INTERACTION_PORTS_COMMENT_REPOSITORY_H_
#define IMAGENOTE_MODULES_INTERACTION_PORTS_COMMENT_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "modules/interaction/domain/comment.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class ICommentRepository {
 public:
  virtual ~ICommentRepository() = default;

  virtual Result<std::uint64_t> Create(const Comment& comment) = 0;
  virtual Result<std::optional<Comment>> FindById(std::uint64_t comment_id) = 0;
  virtual Status Delete(std::uint64_t comment_id) = 0;
  virtual Result<std::vector<Comment>> ListByNote(std::uint64_t note_id, std::size_t limit) = 0;
  virtual Result<std::uint64_t> Count(std::uint64_t note_id) = 0;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_PORTS_COMMENT_REPOSITORY_H_
