#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "v0blox/http/http_request.hpp"
#include "v0blox/http/http_response.hpp"

namespace v0blox::http {

// Values captured from path parameters, e.g. route "/api/v1/users/:username".
struct RouteParams {
  std::vector<std::pair<std::string, std::string>> values;

  std::optional<std::string> get(std::string_view name) const {
    for (const auto& [key, value] : values) {
      if (key == name) return value;
    }
    return std::nullopt;
  }
};

// Small exact-segment router. Supports static segments and ":name" parameters.
class Router {
 public:
  using Handler = std::function<HttpResponse(const HttpRequest&, const RouteParams&)>;

  // Pattern example: "/api/v1/users/:username". Methods are uppercase ("GET", "POST", ...).
  void add(std::string method, std::string pattern, Handler handler);

  // Dispatches the request. Returns 404 / 405 JSON responses when nothing matches.
  // Handler exceptions are not caught here.
  HttpResponse dispatch(const HttpRequest& request) const;

 private:
  struct Route {
    std::string method;
    std::vector<std::string> segments;
    Handler handler;
  };
  static std::vector<std::string> splitPath(std::string_view path);
  std::vector<Route> routes_;
};

}  // namespace v0blox::http
