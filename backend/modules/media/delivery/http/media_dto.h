#ifndef IMAGENOTE_MODULES_MEDIA_DELIVERY_HTTP_MEDIA_DTO_H_
#define IMAGENOTE_MODULES_MEDIA_DELIVERY_HTTP_MEDIA_DTO_H_

#include <string>

#include "delivery/http/http_request.h"
#include "delivery/http/json_object.h"
#include "modules/media/domain/media_object.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

struct UploadedImageDto {
  std::string filename;
  std::string content_type;
  std::string bytes;
};

Result<UploadedImageDto> ParseImageUpload(const HttpRequestContext& request);
JsonObject MediaJson(const MediaView& image);

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_DELIVERY_HTTP_MEDIA_DTO_H_
