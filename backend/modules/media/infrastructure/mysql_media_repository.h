#ifndef IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_MYSQL_MEDIA_REPOSITORY_H_
#define IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_MYSQL_MEDIA_REPOSITORY_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "modules/media/domain/media_object.h"
#include "modules/media/ports/media_repository.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class MySqlMediaRepository final : public IMediaRepository {
 public:
  explicit MySqlMediaRepository(IMySqlClient& client);

  Result<std::uint64_t> Create(const MediaObject& object) override;
  Result<std::optional<MediaObject>> FindById(std::uint64_t id) override;
  Status MarkDeleting(std::uint64_t id, std::chrono::system_clock::time_point updated_at) override;
  Result<std::vector<MediaObject>> ListOrphanedBefore(
      std::chrono::system_clock::time_point created_before, std::size_t limit) override;
  Result<std::vector<MediaObject>> ListDeletingBefore(
      std::chrono::system_clock::time_point updated_before, std::size_t limit) override;
  Result<bool> MarkDeletingIfUnreferenced(
      std::uint64_t id, std::chrono::system_clock::time_point created_before,
      std::chrono::system_clock::time_point updated_at) override;
  Status Delete(std::uint64_t id) override;

 private:
  IMySqlClient& client_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_MYSQL_MEDIA_REPOSITORY_H_
