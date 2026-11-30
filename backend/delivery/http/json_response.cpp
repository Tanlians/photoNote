#include "delivery/http/json_response.h"

namespace imagenote {

std::string JsonResponse::Success(const JsonObject& data, std::string_view request_id) {
  JsonObject envelope;
  envelope.AddInt64("code", 0);
  envelope.AddString("message", "ok");
  envelope.AddObject("data", data);
  envelope.AddString("request_id", request_id);
  return envelope.ToString();
}

std::string JsonResponse::Error(const imagenote::Error& error, std::string_view request_id) {
  JsonObject envelope;
  envelope.AddInt64("code", static_cast<int>(error.code));
  envelope.AddString("message", error.message.empty() ? "error" : error.message);
  envelope.AddNull("data");
  envelope.AddString("request_id", request_id);
  return envelope.ToString();
}

}  // namespace imagenote
