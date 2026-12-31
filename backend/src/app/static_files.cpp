#include "v0blox/app/static_files.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include "v0blox/core/util.hpp"

namespace v0blox {

namespace fs = std::filesystem;

namespace {

struct MimeType {
  const char* extension;
  const char* type;
};

constexpr MimeType kMimeTypes[] = {
    {".html", "text/html; charset=utf-8"},   {".js", "text/javascript; charset=utf-8"},
    {".mjs", "text/javascript; charset=utf-8"}, {".css", "text/css; charset=utf-8"},
    {".json", "application/json; charset=utf-8"}, {".map", "application/json; charset=utf-8"},
    {".svg", "image/svg+xml"},               {".png", "image/png"},
    {".jpg", "image/jpeg"},                  {".jpeg", "image/jpeg"},
    {".gif", "image/gif"},                   {".webp", "image/webp"},
    {".ico", "image/x-icon"},                {".woff", "font/woff"},
    {".woff2", "font/woff2"},                {".ttf", "font/ttf"},
    {".otf", "font/otf"},                    {".txt", "text/plain; charset=utf-8"},
    {".wasm", "application/wasm"},           {".mp3", "audio/mpeg"},
    {".ogg", "audio/ogg"},                   {".wav", "audio/wav"},
};

std::string mimeFor(const std::string& path) {
  const std::string ext = util::toLower(fs::path(path).extension().string());
  for (const auto& entry : kMimeTypes) {
    if (ext == entry.extension) return entry.type;
  }
  return "application/octet-stream";
}

// Splits a decoded URL path into safe segments. Returns nullopt when a segment
// is "." or ".." or contains a NUL byte.
std::optional<std::vector<std::string>> safeSegments(std::string_view path) {
  std::vector<std::string> segments;
  std::size_t pos = 0;
  while (pos < path.size()) {
    std::size_t slash = path.find('/', pos);
    if (slash == std::string_view::npos) slash = path.size();
    std::string_view segment = path.substr(pos, slash - pos);
    if (!segment.empty()) {
      if (segment == "." || segment == "..") return std::nullopt;
      if (segment.find('\0') != std::string_view::npos) return std::nullopt;
      segments.emplace_back(segment);
    }
    pos = slash + 1;
  }
  return segments;
}

}  // namespace

StaticFiles::StaticFiles(std::string rootDir) {
  if (rootDir.empty()) return;
  std::error_code ec;
  fs::path canonical = fs::weakly_canonical(fs::absolute(rootDir, ec), ec);
  if (ec || !fs::is_directory(canonical, ec)) return;
  root_ = canonical.string();
}

std::optional<http::HttpResponse> StaticFiles::serve(const http::HttpRequest& request) const {
  if (root_.empty()) return std::nullopt;

  if (request.method != "GET" && request.method != "HEAD") {
    http::HttpResponse res = http::HttpResponse::json(
        405, {{"error", {{"code", "method_not_allowed"}, {"message", "Method not allowed."}}}});
    res.setHeader("Allow", "GET, HEAD");
    return res;
  }

  auto segments = safeSegments(request.path);
  if (!segments) {
    return http::HttpResponse::json(400, {{"error", {{"code", "bad_request"}, {"message", "Invalid path."}}}});
  }

  const fs::path rootPath(root_);
  std::error_code ec;

  // Root always serves the SPA entry point.
  if (segments->empty()) {
    const std::string indexPath = (rootPath / "index.html").string();
    if (fs::is_regular_file(indexPath, ec)) {
      return serveFile(indexPath, "/index.html");
    }
    return http::HttpResponse::json(404, {{"error", {{"code", "not_found"}, {"message", "Not found."}}}});
  }

  fs::path candidate = rootPath;
  for (const std::string& segment : *segments) candidate /= segment;
  fs::path canonical = fs::weakly_canonical(candidate, ec);
  const std::string canonicalStr = canonical.string();
  const bool insideRoot = (canonicalStr == root_) || (canonicalStr.size() > root_.size() && canonicalStr.compare(0, root_.size(), root_) == 0 && canonicalStr[root_.size()] == '/');
  if (ec || !insideRoot) {
    return http::HttpResponse::json(404, {{"error", {{"code", "not_found"}, {"message", "Not found."}}}});
  }

  if (fs::is_regular_file(canonical, ec)) {
    return serveFile(canonicalStr, request.path);
  }

  // Unknown path without a file extension: let the SPA router handle it.
  const std::string last = segments->empty() ? std::string() : segments->back();
  const bool looksLikeAsset = last.find('.') != std::string::npos;
  const bool acceptsHtml = util::toLower(request.header("accept")).find("text/html") != std::string::npos;
  if (!looksLikeAsset && acceptsHtml) {
    const std::string indexPath = (rootPath / "index.html").string();
    if (fs::is_regular_file(indexPath, ec)) {
      return serveFile(indexPath, "/index.html");
    }
  }
  return http::HttpResponse::json(404, {{"error", {{"code", "not_found"}, {"message", "Not found."}}}});
}

http::HttpResponse StaticFiles::serveFile(const std::string& filePath, const std::string& urlPath) const {
  std::ifstream in(filePath, std::ios::binary);
  if (!in) {
    return http::HttpResponse::json(404, {{"error", {{"code", "not_found"}, {"message", "Not found."}}}});
  }
  std::ostringstream contents;
  contents << in.rdbuf();

  http::HttpResponse res;
  res.status = 200;
  res.setHeader("Content-Type", mimeFor(filePath));
  if (filePath.ends_with("index.html") || urlPath == "/" || urlPath == "/index.html") {
    res.setHeader("Cache-Control", "no-cache");
  } else if (urlPath.rfind("/assets/", 0) == 0) {
    // Vite emits content-hashed file names under /assets.
    res.setHeader("Cache-Control", "public, max-age=31536000, immutable");
  } else {
    res.setHeader("Cache-Control", "public, max-age=300");
  }
  res.setHeader("X-Content-Type-Options", "nosniff");
  res.body = contents.str();
  return res;
}

}  // namespace v0blox
