# v0blox Architecture

Status of this document: describes what exists today (Phase 1-2) and the planned
shape of later phases. Planned parts are labelled **Planned**.

## 1. System overview

```
                          +-----------------------------------+
  Browser (web client)    |  v0blox_server  (C++20)          |
  React + TypeScript      |                                   |
  +-------------------+   |  HttpServer (Asio, 1 I/O thread)  |
  | Landing / Login / |-->|    -> Router                      |
  | Register / Home   |   |    -> App (API + static files)    |     +---------------+
  +-------------------+   |       -> Auth / Users / Audit     |---->| SQLite (WAL)  |
           |              |       -> SessionRepository       |     | users         |
           | HTTPS/HTTP   |  Worker pool (Argon2id, DB, JSON) |     | sessions      |
           +--------------|  Modules: auth, users, audit,     |     | audit_log     |
                          |           http, db, core          |     +---------------+
                          +-----------------------------------+
```

- One C++ process (`v0blox_server`) is the API and (optionally) the static host
  for the built web client.
- The web client calls `/api/v1/*` on the same origin. In development, Vite
  proxies `/api` to the backend.
- **Planned**: Redis (cache, shared rate limits, presence), PostgreSQL
  (production persistence), dedicated game servers, a gateway for WebSocket
  realtime traffic.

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
| app | `app`, `static_files` | Route table, auth/CSRF/rate-limit glue, static SPA hosting |

### Request path

1. `HttpServer` (Asio, one I/O thread) accepts a TCP connection and reads one
   request head (limit 16 KB) plus `Content-Length` body (limit 1 MiB by
   default). Requests with `Transfer-Encoding` are rejected with `501`.
   A 30 s timer closes idle or slow connections.
2. The parsed `HttpRequest` is posted to the worker `ThreadPool`.
3. `App::handle` picks the API path or the static file handler.
   - API: per-IP API limit, origin check for cookie-authenticated unsafe
     methods, then `Router::dispatch`.
   - Static: path traversal protection, MIME type, cache headers, SPA fallback
     to `index.html`.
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
- `RateLimiter` is process-local and mutex-protected.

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
- **Sessions**: 32 random bytes from `getrandom(2)`, base64url encoded. Only the
  BLAKE2b-256 hex digest is stored. Transport: `v0_session` cookie with
  `HttpOnly; SameSite=Lax; Path=/` (plus `Secure` when `V0_SECURE_COOKIES=true`),
  or `Authorization: Bearer <token>` for API clients.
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

Not implemented yet: email verification, password reset, CAPTCHA/bot defence,
shared rate limits across instances, moderation tooling, 2FA.

## 5. Web client

- React 18 + TypeScript + Vite, React Router 6. State: one `AuthContext` that
  hydrates from `GET /api/v1/auth/session` and exposes login/register/logout/
  updateProfile.
- Pages: `/` landing, `/login`, `/register`, `/home` (guarded dashboard),
  `*` 404. The dashboard sidebar shows planned modules with a "Soon" badge and
  no clickable dead controls.
- Design system in `web/src/styles.css`: colour/spacing/radius tokens, buttons,
  inputs, cards, badges, alerts, spinner, avatar, responsive layouts and
  reduced-motion support.
- Errors: `ApiError` carries `status`, `code`, `message`, `fields`; forms show a
  form-level alert plus per-field messages.

## 6. Planned architecture for later phases

- **3D engine and game client** (Phase 4): C++20 engine library (rendering,
  physics, scene graph, asset pipeline, audio) with a client shell. Engine and
  client framework choice is tracked in DECISIONS.md (ADR-008, open).
- **Realtime** (Phase 5): WebSocket gateway for lobbies/chat; dedicated
  authoritative game servers in C++ (fixed-tick simulation, UDP or WebSocket
  transport), client prediction + server reconciliation + interpolation;
  orchestration service for matchmaking/instance lifecycle.
- **Studio** (Phase 6): browser-based editor with a scene hierarchy, viewport,
  inspector, asset browser and a sandboxed script VM (Luau candidate) that runs
  on the game servers, never native user code.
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
- Web: `tsc --noEmit` + `vite build`. No web unit/e2e tests yet.
- CI workflow runs the backend build + `ctest` and the web build (not yet run on
  GitHub).
