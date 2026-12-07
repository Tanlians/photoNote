#ifndef IMAGENOTE_DELIVERY_HTTP_MULTIPART_H_
#define IMAGENOTE_DELIVERY_HTTP_MULTIPART_H_

#include <string>
#include <string_view>
#include <vector>

#include "shared/result.h"

namespace imagenote {

struct MultipartPart {
  std::string name;
  std::string filename;
  std::string content_type;
  std::string data;
};

// Parses a single multipart/form-data body. The caller must pass the request's
// Content-Type header and the already size-limited body. Rejects malformed
// boundaries, duplicate headers, too many parts and oversized headers.
Result<std::vector<MultipartPart>> ParseMultipartFormData(std::string_view content_type,
                                                          std::string_view body);

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_MULTIPART_H_
