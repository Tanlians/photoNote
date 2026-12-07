#ifndef IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_MYSQL_LIKE_REPOSITORY_H_
#define IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_MYSQL_LIKE_REPOSITORY_H_

#include <chrono>
#include <cstdint>

#include "modules/interaction/ports/like_repository.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class MySqlLikeRepository final : public ILikeRepository {
 public:
  explicit MySqlLikeRepository(IMySqlClient& client);

  Status Add(std::uint64_t user_id, std::uint64_t note_id,
             std::chrono::system_clock::time_point created_at) override;
  Status Remove(std::uint64_t user_id, std::uint64_t note_id) override;
  Result<std::uint64_t> Count(std::uint64_t note_id) override;
  Result<bool> IsLiked(std::uint64_t user_id, std::uint64_t note_id) override;

 private:
  IMySqlClient& client_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_INFRASTRUCTURE_MYSQL_LIKE_REPOSITORY_H_
