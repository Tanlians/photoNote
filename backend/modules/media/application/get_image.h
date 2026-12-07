#ifndef IMAGENOTE_MODULES_MEDIA_APPLICATION_GET_IMAGE_H_
#define IMAGENOTE_MODULES_MEDIA_APPLICATION_GET_IMAGE_H_

#include <cstdint>

#include "modules/media/domain/media_object.h"
#include "modules/media/ports/media_repository.h"
#include "modules/media/ports/media_storage.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class GetImage {
 public:
  GetImage(IMediaRepository& repository, IMediaStorage& storage);

  Result<MediaView> Execute(std::uint64_t media_id) const;

 private:
  IMediaRepository& repository_;
  IMediaStorage& storage_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_APPLICATION_GET_IMAGE_H_
