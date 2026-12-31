# v0blox Architecture

Status of this document: describes what exists today (Phase 1-2) and the planned
shape of later phases. Planned parts are labelled **Planned**.

## 1. System overview

```
  +-----------------------------------------+          +--------------------------------------+
  |  v0blox_client.exe  (C++20, Win32 GUI)  |          |  v0blox_server.exe  (C++20)          |
  |                                         |          |                                      |
  |  Win32 screens: sign in / create        |  HTTP/1.1|  HttpServer (Asio, 1 I/O thread)     |
  |  account / dashboard + profile editor   |--------->|    -> Router                         |
  |  v0blox_client_core:                    |  JSON    |    -> App (API + optional static)    |
  |    ApiClient + HTTP transport (Asio)    |          |       -> Auth / Users / Audit        |
  +-----------------------------------------+          |       -> SessionRepository           |
                                                       |  Worker pool (Argon2id, DB, JSON)    |
                                                       |  Modules: auth, users, audit, http,  |
                                                       |           db, core                   |
                                                       |                                      |
                                                       |  SQLite (WAL): users, sessions,      |
                                                       |  audit_log, schema_migrations        |
                                                       +--------------------------------------+
```

- Two native C++20 executables. The server is cross-platform (Linux and
  Windows); the client is a native Windows app (Win32 GUI) built on a
  platform-neutral C++ API client core.
- The client talks to the server over plain HTTP/1.1 + JSON (`http://host:port`).
  It receives the session token from the `Set-Cookie` header at register/login
  and sends it as `Authorization: Bearer <token>` on later calls.
- There is **no web client** any more. The move from React to a native C++
  client is recorded in DECISIONS.md (ADR-010). The server's optional static
  file hosting remains for a future website.
- **Planned**: Redis (cache, shared rate limits, presence), PostgreSQL
  (production persistence), dedicated game servers, WebSocket gateway.

## 2. Backend modules

All backend code lives in `v0blox_core` (static library); `main.cpp` only wires
and runs it, so tests can exercise the full app in-process.

| Module | Location | Responsibility |
|--------|----------|----------------|
| core/config | `backend/src/core/config.cpp` | Environment-driven configuration with validation |
| core/logger | `backend/src/core/logger.cpp` | Thread-safe structured line logger (UTC, key=value) |
| core/error | `include/v0blox/core/error.hpp` | `ApiError` mapped to HTTP error JSON |
| core/util | `backend/src/core/util.cpp` | base64url, URL decode, CSPRNG tokens, BLAKE2b-256, time |
| core/validation | `backend/src/core/validation.cpp` | Input rules for usernames, emails, passwords, profile fields |
| core/rate_limiter | `backend/src/core/rate_limiter.cpp` | Fixed-window in-memory limiter |
| core/thread_pool | `backend/src/core/thread_pool.cpp` | Fixed worker pool for request handlers |
| db/database | `backend/src/db/database.cpp` | Thread-safe SQLite wrapper, prepared statements, transactions/savepoints |
| db/migrations | `backend/src/db/migrations.cpp` | Versioned SQL migrations embedded at build time |
| users | `user_repository`, `user_service` | User records, public profile, profile updates |
| auth | `password`, `session_repository`, `auth_service` | Argon2id hashing, sessions, register/login/logout/authenticate |
| audit | `audit_log` | Append-only security event log |
| http | `http_request`, `http_response`, `router`, `http_server` | HTTP/1.1 parsing, routing, async server |
| app | `app`, `static_files` | Route table, auth/CSRF/rate-limit glue, optional static hosting |

### Request path

1. `HttpServer` (Asio, one I/O thread) accepts a TCP connection and reads one
   request head (limit 16 KB) plus `Content-Length` body (limit 1 MiB by
   default). Requests with `Transfer-Encoding` are rejected with `501`.
   A 30 s timer closes idle or slow connections.
2. The parsed `HttpRequest` is posted to the worker `ThreadPool`.
3. `App::handle` picks the API path or the static file handler.
   - API: per-IP API limit, origin check for cookie-authenticated unsafe
     methods, then `Router::dispatch`.
   - Static (optional): path traversal protection, MIME type, cache headers,
     SPA fallback to `index.html`.
4. Handlers throw `ApiError` for expected failures; `App` converts them to the
   JSON error shape. Unexpected exceptions become `500` and are logged.
5. The response is posted back to the I/O thread and written with keep-alive
   when the client allows it. `HEAD` responses keep `Content-Length` with no body.
6. Each request is logged: method, path (no query string), status, duration, IP.

### Concurrency model

- One I/O thread runs the Asio event loop. All blocking work (Argon2id hashing,
  database calls, file reads) runs in the worker pool (default
  `min(4, hardware_concurrency)` threads, at least 2).
- `db::Database` serialises access with one recursive mutex around a single
  SQLite connection (`FULLMUTEX`, WAL for file databases). Writes are wrapped in
  `BEGIN IMMEDIATE` transactions; nested `transaction()` calls use savepoints.
  Parent folders of the database file are created on open.
- `RateLimiter` is process-local and mutex-protected.

### Platform portability (Windows / Linux)

| Concern | POSIX | Windows |
|---------|-------|---------|
| Network | Asio (epoll/io_uring) | Asio (winsock, `ws2_32`/`mswsock`) |
| Random bytes | `getrandom(2)` | `BCryptGenRandom` (`bcrypt.dll`) |
| UTC time | `gmtime_r`, `timegm` | `gmtime_s`, `_mkgmtime` |
| Stop signal | `asio::signal_set` (SIGINT/SIGTERM) | `SetConsoleCtrlHandler` |
| Console encoding | UTF-8 | UTF-8 log output; client GUI uses UTF-16 Win32 APIs |

The Windows executables are built with MinGW-w64 (llvm-mingw or GCC) cross or
native, or MSVC; the MinGW builds link the runtime statically (`-static`).

## 3. Data model (migration 0001)

- `users`: id, username (display form) + `username_lower` (UNIQUE), email +
  `email_lower` (UNIQUE), display_name, bio, avatar_color, password_hash,
  role (`member|creator|moderator|admin`), status (`active|restricted|banned`),
  created_at, updated_at.
- `sessions`: id, user_id (FK, cascade delete), token_hash (UNIQUE), created_at,
  expires_at, last_seen_at, ip, user_agent.
- `audit_log`: id, actor_user_id (FK, nullable), action, target, ip, metadata
  (JSON text), created_at.
- `schema_migrations`: version, name, applied_at.

Migrations are SQL files in `db/migrations/NNNN_name.sql`. `scripts/embed_migrations.py`
turns them into a generated C++ source at build time, so the binary is
self-contained. Never edit an applied migration; add a new file.

## 4. Security model

- **Passwords**: Argon2id (`m=19456 KiB, t=2, p=1`, 16-byte random salt, 32-byte
  hash), encoded per password so parameters can be raised later.
- **Sessions**: 32 random bytes from the system CSPRNG, base64url encoded. Only
  the BLAKE2b-256 hex digest is stored. Transport: `v0_session` cookie with
  `HttpOnly; SameSite=Lax; Path=/` (plus `Secure` when `V0_SECURE_COOKIES=true`),
  or `Authorization: Bearer <token>`. The Windows client stores the token in
  memory only and sends it as a bearer token.
- **CSRF**: cookie-authenticated, state-changing requests with an `Origin`
  header must match `V0_PUBLIC_ORIGIN`, the configured allow-list, or the
  `Host` header. `SameSite=Lax` is a second layer. Bearer-token requests are
  not cookie-authenticated and are exempt.
- **Brute force**: per-IP limit on register+login, per-account limit on login
  (keyed by submitted login identifier), plus a general API limit. Failed and
  successful logins are written to `audit_log`.
- **Enumeration/timing**: login returns the same `401 invalid_credentials` for
  unknown account and wrong password, and runs a dummy Argon2id verification for
  unknown accounts.
- **SQL injection**: every query uses bound parameters.
- **Input validation**: server-side rules for every field; unknown profile
  fields are rejected. Error responses never echo stored hashes or emails.
- **HTTP hardening**: request size/header limits, timeouts, `nosniff` and
  `Referrer-Policy` headers, path traversal protection for static files,
  no request body echo, internal errors logged but not exposed.
- **Logging**: request log includes path only (no query strings, no bodies, no
  tokens). Session tokens are never logged.
- **Client transport**: plain HTTP, 15 s timeout per request, no TLS yet (see
  ADR-012). Tokens are not written to disk.

Not implemented yet: email verification, password reset, CAPTCHA/bot defence,
shared rate limits across instances, moderation tooling, 2FA, TLS for the client.

## 5. Native client (C++20, Win32)

```
client/
  include/v0blox/client/api_client.hpp      ApiClient, User, Session, Error
  include/v0blox/client/http_transport.hpp  URL parsing, HTTP exchange
  src/api_client.cpp                        API calls + error mapping
  src/http_transport.cpp                    Asio async connect/write/read with timeout
  win32/main.cpp                            Win32 GUI (sidebar, owner-drawn widgets, screens, actions)
  win32/app.ico                             app icon (generated by scripts/make_icon.py)
  win32/app.rc, app.manifest                Common Controls v6 manifest, version info
```

- **Core (`v0blox_client_core`)**: platform-neutral C++20 static library. It
  speaks HTTP/1.1 to the server: one request per connection (`Connection:
  close`), 15 s timeout, reads `Set-Cookie: v0_session=...` from login/register
  and sends `Authorization: Bearer` afterwards. API failures become
  `ApiClient::Error{status, code, message, fields}`; network failures use
  `status = 0, code = "network_error"`. The same core is tested on Linux
  against the real server.
- **GUI (`v0blox_client.exe`, subsystem Windows GUI)**: one top-level window
  with three screens built from standard Win32 controls (STATIC, EDIT, BUTTON):
  - **Sign in**: username/email, password, editable server URL, error area.
  - **Create account**: username, email, optional display name, password.
  - **Dashboard**: welcome line, avatar preview (custom-drawn circle with
    initials), display name, bio (multiline), avatar colour hex field + ten
    colour swatches (owner-drawn), Save, Sign out, account facts (username,
    role, member since, session expiry).
  - Dark colour scheme via `WM_CTLCOLORSTATIC` / `WM_CTLCOLOREDIT`; Segoe UI
    fonts; Tab moves between controls (`IsDialogMessage`); Enter submits the
    current form.
  - Network calls are synchronous on the UI thread with a wait cursor (fine for
    a local or LAN server; a worker thread is a later improvement).
  - No third-party GUI toolkit: only `user32` and `gdi32`.
- **Not yet**: TLS, password change/recovery screens, avatars/inventory,
  friends/chat, game discovery, Studio.

## 6. Planned architecture for later phases

- **3D engine and game client** (Phase 4): C++20 engine library (rendering,
  physics, scene graph, asset pipeline, audio) with the native C++ client as
  host. Engine and rendering technology choice is tracked in DECISIONS.md
  (ADR-008, open).
- **Realtime** (Phase 5): WebSocket gateway for lobbies/chat; dedicated
  authoritative game servers in C++ (fixed-tick simulation, UDP or WebSocket
  transport), client prediction + server reconciliation + interpolation;
  orchestration service for matchmaking/instance lifecycle.
- **Studio** (Phase 6): editor with a scene hierarchy, viewport, inspector,
  asset browser and a sandboxed script VM (Luau candidate) that runs on the
  game servers, never native user code. Primary surface is planned as a web
  Studio; the desktop client hosts play and creator tools.
- **Persistence at scale** (Phase 5+/9): PostgreSQL adapter behind repository
  interfaces, Redis for shared rate limits/sessions/presence, horizontal gateway
  scaling, object storage for assets.
- **Social, avatar economy** (Phases 7-8): friends, groups, chat, inventory,
  marketplace with atomic server-side transactions and immutable ledger entries.

## 7. Testing strategy

- `backend/tests`: doctest unit tests for util, validation, rate limiter, thread
  pool, password hashing, migrations, repositories, and auth/user services; HTTP
  integration tests start the real `App` + `HttpServer` on an ephemeral port and
  talk raw TCP, covering the full account flow, error paths, CSRF, rate limits,
  keep-alive, protocol limits, restart persistence and static file serving.
- `client/tests`: the C++ API client core is driven against the real server
  (register, session, profile update, logout, login, error mapping, network
  errors, URL validation).
- Total: 55 test cases, 1217 assertions (Linux build).
- The Win32 GUI itself (`client/win32/main.cpp`) is compiled by the MinGW-w64
  cross build and checked for warnings, but **was not executed** in the Linux
  development VM (no Windows or Wine). Smoke-test on Windows first.
- CI workflow runs the Linux build + `ctest` and the Windows cross build (not
  yet run on GitHub).
