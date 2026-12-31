#include "v0blox/http/router.hpp"

#include <set>

namespace v0blox::http {

std::vector<std::string> Router::splitPath(std::string_view path) {
  std::vector<std::string> segments;
  std::size_t pos = 0;
  while (pos < path.size()) {
    std::size_t slash = path.find('/', pos);
    if (slash == std::string_view::npos) slash = path.size();
    if (slash > pos) segments.emplace_back(path.substr(pos, slash - pos));
    pos = slash + 1;
  }
  return segments;
}

void Router::add(std::string method, std::string pattern, Handler handler) {
  Route route;
  route.method = std::move(method);
  route.segments = splitPath(pattern);
  route.handler = std::move(handler);
  routes_.push_back(std::move(route));
}

HttpResponse Router::dispatch(const HttpRequest& request) const {
  const std::vector<std::string> pathSegments = splitPath(request.path);
  std::set<std::string> allowedMethods;
  bool pathMatched = false;

  for (const Route& route : routes_) {
    if (route.segments.size() != pathSegments.size()) continue;
    RouteParams params;
    bool matched = true;
    for (std::size_t i = 0; i < route.segments.size(); ++i) {
      const std::string& pattern = route.segments[i];
      if (!pattern.empty() && pattern[0] == ':' && pattern.size() > 1) {
        if (pathSegments[i].empty()) {
          matched = false;
          break;
        }
        params.values.emplace_back(pattern.substr(1), pathSegments[i]);
      } else if (pattern != pathSegments[i]) {
        matched = false;
        break;
      }
    }
    if (!matched) continue;
    pathMatched = true;
    allowedMethods.insert(route.method);
    if (route.method == request.method) {
      return route.handler(request, params);
    }
  }

  if (pathMatched) {
    std::string allow;
    for (const std::string& method : allowedMethods) {
      if (!allow.empty()) allow += ", ";
      allow += method;
    }
    HttpResponse res = HttpResponse::json(
        405, {{"error", {{"code", "method_not_allowed"}, {"message", "Method not allowed for this route."}}}});
    res.setHeader("Allow", allow);
    return res;
  }
  return HttpResponse::json(
      404, {{"error", {{"code", "not_found"}, {"message", "API route not found."}}}});
}

}  // namespace v0blox::http
