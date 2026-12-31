# Changelog

All notable changes to v0blox. Format follows Keep a Changelog; versions follow
Semantic Versioning (0.x = alpha).

## [0.1.0] - 2026-12-31

First working vertical slice: foundation + accounts + web client.

### Added

- **Backend (C++20, Asio)**
  - Async HTTP/1.1 server with keep-alive, request head/body limits, timeouts
    and a worker thread pool for handlers.
  - Router with `:param` path segments, JSON error responses, 404/405 handling.
  - Config from environment variables with validation; structured UTC logger.
  - SQLite persistence: thread-safe wrapper with prepared statements and nested
    transactions, versioned migrations embedded at build time.
  - Schema `0001_init`: `users`, `sessions`, `audit_log`, `schema_migrations`.
  - Accounts API: register, login (username or email), logout, session.
  - Profiles API: `GET/PATCH /api/v1/users/me`, public `GET /api/v1/users/:username`.
  - Argon2id password hashing; session tokens stored as BLAKE2b-256 hashes;
    `HttpOnly; SameSite=Lax` cookie plus bearer token support.
  - CSRF origin check for cookie-authenticated writes, per-IP and per-account
    rate limits, audit log, uniform login failure response with dummy hash.
  - Static hosting of the built web client with SPA fallback, MIME types,
    cache headers and path traversal protection.
  - Health endpoint `GET /api/v1/health`.
- **Web client (React 18 + TypeScript + Vite)**
  - Design system CSS (tokens, buttons, forms, cards, badges, alerts, avatar,
    responsive layouts, reduced-motion support).
  - Landing page (what is live vs roadmap), sign-in page, sign-up page with
    per-field validation errors, guarded dashboard with profile editor (display
    name, bio, avatar colour), account summary, logout, 404 page.
  - Typed API client and auth context.
- **Tests**: 51 doctest test cases / 1161 assertions (unit + HTTP integration).
- **Project docs**: ROADMAP, PROGRESS, ARCHITECTURE, TODO, CURRENT_STATUS,
  DECISIONS, README, CHANGELOG.
- **Tooling**: CMake build, migration embedding script, vendored dependencies
  (pinned), Dockerfile (unverified), GitHub Actions CI workflow (unverified),
  `.env.example`, `.gitignore`.
