#ifndef IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REPOSITORY_H_
#define IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REPOSITORY_H_

#include <cstdint>
#include <optional>

#include "modules/media/domain/media_object.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class IMediaRepository {
 public:
  virtual ~IMediaRepository() = default;

  virtual Result<std::uint64_t> Create(const MediaObject& object) = 0;
  virtual Result<std::optional<MediaObject>> FindById(std::uint64_t id) = 0;
  virtual Status MarkDeleting(std::uint64_t id,
                              std::chrono::system_clock::time_point updated_at) = 0;
  virtual Status Delete(std::uint64_t id) = 0;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_REPOSITORY_H_
