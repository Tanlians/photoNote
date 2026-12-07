#include "delivery/http/router.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace imagenote {
namespace {

std::vector<std::string> SplitPath(std::string_view path) {
  while (!path.empty() && path.front() == '/') {
    path.remove_prefix(1);
  }
  while (!path.empty() && path.back() == '/') {
    path.remove_suffix(1);
  }

  std::vector<std::string> segments;
  std::size_t start = 0;
  while (start <= path.size()) {
    const std::size_t end = path.find('/', start);
    const std::size_t stop = end == std::string_view::npos ? path.size() : end;
    segments.emplace_back(path.substr(start, stop - start));
    if (end == std::string_view::npos) {
      break;
    }
    start = end + 1;
  }
  if (segments.size() == 1 && segments.front().empty()) {
    segments.clear();
  }
  return segments;
}

bool IsParameter(std::string_view segment) {
  return segment.size() > 1 && segment.front() == ':';
}

}  // namespace

void Router::Add(HttpMethod method, std::string pattern, Handler handler, RouteOptions options) {
  Route route;
  route.method = method;
  route.segments = SplitPath(pattern);
  route.handler = std::move(handler);
  route.options = options;

  // Later registration for the same method+pattern replaces the earlier one.
  for (Route& existing : routes_) {
    if (existing.method == method && existing.segments == route.segments) {
      existing.handler = std::move(route.handler);
      existing.options = route.options;
      return;
    }
  }
  routes_.push_back(std::move(route));
}

RouteMatch Router::Match(HttpMethod method, std::string_view path) const {
  const std::vector<std::string> parts = SplitPath(path);
  std::vector<HttpMethod> allowed;

  for (const Route& route : routes_) {
    if (route.segments.size() != parts.size()) {
      continue;
    }

    std::map<std::string, std::string> params;
    bool matches = true;
    for (std::size_t i = 0; i < parts.size(); ++i) {
      const std::string& pattern_segment = route.segments[i];
      if (IsParameter(pattern_segment)) {
        if (parts[i].empty()) {
          matches = false;
          break;
        }
        params.emplace(pattern_segment.substr(1), parts[i]);
      } else if (pattern_segment != parts[i]) {
        matches = false;
        break;
      }
    }
    if (!matches) {
      continue;
    }

    if (route.method == method) {
      RouteMatch match;
      match.kind = RouteMatch::Kind::kFound;
      match.handler = route.handler;
      match.params = std::move(params);
      match.requires_auth = route.options.requires_auth;
      return match;
    }
    allowed.push_back(route.method);
  }

  if (!allowed.empty()) {
    std::sort(allowed.begin(), allowed.end(), [](HttpMethod lhs, HttpMethod rhs) {
      return static_cast<int>(lhs) < static_cast<int>(rhs);
    });
    allowed.erase(std::unique(allowed.begin(), allowed.end()), allowed.end());

    RouteMatch match;
    match.kind = RouteMatch::Kind::kMethodNotAllowed;
    match.allowed = std::move(allowed);
    return match;
  }

  return RouteMatch{};
}

}  // namespace imagenote
