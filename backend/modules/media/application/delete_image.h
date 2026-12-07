#ifndef IMAGENOTE_MODULES_MEDIA_APPLICATION_DELETE_IMAGE_H_
#define IMAGENOTE_MODULES_MEDIA_APPLICATION_DELETE_IMAGE_H_

#include <cstdint>

#include "modules/media/ports/media_reference_checker.h"
#include "modules/media/ports/media_repository.h"
#include "modules/media/ports/media_storage.h"
#include "shared/ports/clock.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class DeleteImage {
 public:
  DeleteImage(IMediaRepository& repository, IMediaStorage& storage,
              IMediaReferenceChecker& reference_checker, IClock& clock);

  Status Execute(std::uint64_t media_id, std::uint64_t owner_user_id) const;

 private:
  IMediaRepository& repository_;
  IMediaStorage& storage_;
  IMediaReferenceChecker& reference_checker_;
  IClock& clock_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_APPLICATION_DELETE_IMAGE_H_
