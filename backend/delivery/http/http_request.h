#ifndef IMAGENOTE_DELIVERY_HTTP_HTTP_REQUEST_H_
#define IMAGENOTE_DELIVERY_HTTP_HTTP_REQUEST_H_

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "shared/result.h"

namespace imagenote {

enum class HttpMethod { kGet, kPost, kPut, kPatch, kDelete, kHead, kOptions };

inline std::string_view ToString(HttpMethod method) {
  switch (method) {
    case HttpMethod::kGet:
      return "GET";
    case HttpMethod::kPost:
      return "POST";
    case HttpMethod::kPut:
      return "PUT";
    case HttpMethod::kPatch:
      return "PATCH";
    case HttpMethod::kDelete:
      return "DELETE";
    case HttpMethod::kHead:
      return "HEAD";
    case HttpMethod::kOptions:
      return "OPTIONS";
  }
  return "UNKNOWN";
}

// Transport-neutral request passed to a handler. Header keys are lowercase.
struct HttpRequestContext {
  HttpMethod method = HttpMethod::kGet;
  std::string path;
  std::string query;
  std::map<std::string, std::string> path_params;
  std::map<std::string, std::string> headers;
  std::string body;
  std::string client_ip;
  std::string request_id;
  std::optional<uint64_t> user_id;
  std::optional<uint64_t> session_id;
};

// Transport-neutral response produced by a handler and serialized by the
// delivery adapter. Header keys are lowercase.
struct HttpResponse {
  int status = 200;
  std::map<std::string, std::string> headers;
  std::string body;
};

using Handler = std::function<Status(const HttpRequestContext&, HttpResponse&)>;

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_HTTP_REQUEST_H_
