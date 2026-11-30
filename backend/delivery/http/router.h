#ifndef IMAGENOTE_DELIVERY_HTTP_ROUTER_H_
#define IMAGENOTE_DELIVERY_HTTP_ROUTER_H_

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "delivery/http/http_request.h"

namespace imagenote {

struct RouteMatch {
  enum class Kind { kFound, kNotFound, kMethodNotAllowed };

  Kind kind = Kind::kNotFound;
  Handler handler;
  std::map<std::string, std::string> params;
  std::vector<HttpMethod> allowed;
};

// Small exact/segment router. Patterns may contain :name segments that capture
// exactly one non-empty path segment. A later registration for the same
// method+pattern replaces the earlier handler.
class Router {
 public:
  void Add(HttpMethod method, std::string pattern, Handler handler);

  RouteMatch Match(HttpMethod method, std::string_view path) const;

 private:
  struct Route {
    HttpMethod method;
    std::vector<std::string> segments;
    Handler handler;
  };

  std::vector<Route> routes_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_ROUTER_H_
