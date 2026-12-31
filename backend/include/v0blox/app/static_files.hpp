#pragma once

#include <optional>
#include <string>

#include "v0blox/http/http_request.hpp"
#include "v0blox/http/http_response.hpp"

namespace v0blox {

// Serves the built web client (single-page app) from a directory.
// - Rejects path traversal.
// - Falls back to index.html for client-side routes.
// - Sets MIME types and cache headers.
class StaticFiles {
 public:
  explicit StaticFiles(std::string rootDir);

  bool enabled() const { return !root_.empty(); }

  // Returns nullopt only when static serving is disabled.
  std::optional<http::HttpResponse> serve(const http::HttpRequest& request) const;

 private:
  http::HttpResponse serveFile(const std::string& filePath, const std::string& urlPath) const;

  std::string root_;  // canonical absolute path, or empty when disabled
};

}  // namespace v0blox
