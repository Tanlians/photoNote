#ifndef IMAGENOTE_DELIVERY_HTTP_ROUTER_H_
#define IMAGENOTE_DELIVERY_HTTP_ROUTER_H_

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "delivery/http/http_request.h"

namespace imagenote {

struct RouteOptions {
  bool requires_auth = false;
};

struct RouteMatch {
  enum class Kind { kFound, kNotFound, kMethodNotAllowed };

  Kind kind = Kind::kNotFound;
  Handler handler;
  std::map<std::string, std::string> params;
  std::vector<HttpMethod> allowed;
  bool requires_auth = false;
};

// Small exact/segment router. Patterns may contain :name segments that capture
// exactly one non-empty path segment. A later registration for the same
// method+pattern replaces the earlier handler and options.
class Router {
 public:
  void Add(HttpMethod method, std::string pattern, Handler handler, RouteOptions options = {});

  RouteMatch Match(HttpMethod method, std::string_view path) const;

 private:
  struct Route {
    HttpMethod method;
    std::vector<std::string> segments;
    Handler handler;
    RouteOptions options;
  };

  std::vector<Route> routes_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_ROUTER_H_
