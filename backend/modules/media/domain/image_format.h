#ifndef IMAGENOTE_MODULES_MEDIA_DOMAIN_IMAGE_FORMAT_H_
#define IMAGENOTE_MODULES_MEDIA_DOMAIN_IMAGE_FORMAT_H_

#include <string_view>

#include "shared/result.h"

namespace imagenote {
namespace media {

enum class ImageFormat {
  kJpeg,
  kPng,
  kGif,
  kWebp,
};

// Detects the format from magic bytes. SVG and other non-raster formats are
// intentionally rejected in Phase 3.
Result<ImageFormat> DetectImageFormat(std::string_view bytes);

// Content-Type may include parameters; comparison is case-insensitive.
bool MatchesMimeType(ImageFormat format, std::string_view content_type);

// The filename extension must agree with the detected format. Only the final
// path component is considered; client paths are never used as storage paths.
bool MatchesFilename(ImageFormat format, std::string_view filename);

const char* MimeTypeFor(ImageFormat format);
const char* ExtensionFor(ImageFormat format);

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_DOMAIN_IMAGE_FORMAT_H_
