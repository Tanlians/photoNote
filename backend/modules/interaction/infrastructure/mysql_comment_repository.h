#ifndef IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_MYSQL_COMMENT_REPOSITORY_H_
#define IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_MYSQL_COMMENT_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "modules/interaction/domain/comment.h"
#include "modules/interaction/ports/comment_repository.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class MySqlCommentRepository final : public ICommentRepository {
 public:
  explicit MySqlCommentRepository(IMySqlClient& client);

  Result<std::uint64_t> Create(const Comment& comment) override;
  Result<std::optional<Comment>> FindById(std::uint64_t comment_id) override;
  Status Delete(std::uint64_t comment_id) override;
  Result<std::vector<Comment>> ListByNote(std::uint64_t note_id, std::size_t limit) override;
  Result<std::uint64_t> Count(std::uint64_t note_id) override;

 private:
  IMySqlClient& client_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_MYSQL_COMMENT_REPOSITORY_H_
