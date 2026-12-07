#ifndef IMAGENOTE_MODULES_MEDIA_DELIVERY_HTTP_MEDIA_HANDLERS_H_
#define IMAGENOTE_MODULES_MEDIA_DELIVERY_HTTP_MEDIA_HANDLERS_H_

#include "delivery/http/http_request.h"
#include "modules/media/application/delete_image.h"
#include "modules/media/application/get_image.h"
#include "modules/media/application/upload_image.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class MediaHandlers {
 public:
  MediaHandlers(UploadImage& upload, GetImage& get, DeleteImage& remove);

  Status Upload(const HttpRequestContext& request, HttpResponse& response) const;
  Status Get(const HttpRequestContext& request, HttpResponse& response) const;
  Status Delete(const HttpRequestContext& request, HttpResponse& response) const;

 private:
  UploadImage& upload_;
  GetImage& get_;
  DeleteImage& remove_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_DELIVERY_HTTP_MEDIA_HANDLERS_H_
