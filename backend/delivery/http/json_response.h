#ifndef IMAGENOTE_DELIVERY_HTTP_JSON_RESPONSE_H_
#define IMAGENOTE_DELIVERY_HTTP_JSON_RESPONSE_H_

#include <string>
#include <string_view>

#include "delivery/http/json_object.h"
#include "shared/error.h"

namespace imagenote {

class JsonResponse {
 public:
  static std::string Success(const JsonObject& data, std::string_view request_id);
  static std::string Error(const Error& error, std::string_view request_id);
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_JSON_RESPONSE_H_
