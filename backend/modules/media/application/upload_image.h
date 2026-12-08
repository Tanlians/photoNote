#ifndef IMAGENOTE_MODULES_MEDIA_APPLICATION_UPLOAD_IMAGE_H_
#define IMAGENOTE_MODULES_MEDIA_APPLICATION_UPLOAD_IMAGE_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "modules/media/domain/media_object.h"
#include "modules/media/ports/content_hasher.h"
#include "modules/media/ports/media_repository.h"
#include "modules/media/ports/media_storage.h"
#include "shared/ports/clock.h"
#include "shared/ports/random.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

struct UploadImageRequest {
  std::uint64_t owner_user_id = 0;
  std::string filename;
  std::string content_type;
  std::string bytes;
};

class UploadImage {
 public:
  UploadImage(IMediaRepository& repository, IMediaStorage& storage, IContentHasher& hasher,
              IRandom& random, IClock& clock, std::uint64_t max_bytes);

  Result<MediaView> Execute(const UploadImageRequest& request) const;

 private:
  IMediaRepository& repository_;
  IMediaStorage& storage_;
  IContentHasher& hasher_;
  IRandom& random_;
  IClock& clock_;
  std::uint64_t max_bytes_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_APPLICATION_UPLOAD_IMAGE_H_
