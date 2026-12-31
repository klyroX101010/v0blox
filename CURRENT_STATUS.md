# v0blox - Current Status

Single source of truth for the project state. Last updated: **2026-12-31**
(end of session 1).

## Snapshot

| Field | Value |
|-------|-------|
| Current phase | **Phase 1 complete (for the vertical slice); Phase 2 in progress** |
| Overall estimated completion | **~8%** of the full TASK.MD vision (Phase 1 ~85%, Phase 2 ~40%, Phase 3 ~10%, Phases 4-10: 0%) |
| Build status | Backend: builds clean on GCC 13.3 (`-Wall -Wextra -Wpedantic -Wshadow`, no warnings). Web: `tsc --noEmit` + `vite build` pass |
| Test status | Backend: **51/51 test cases, 1161/1161 assertions pass** (`./build/v0blox_tests`). Web: no automated tests yet |
| Last completed task | Vertical slice: register / login / session / profile over C++ API + SQLite persistence + React client, verified in a real browser |
| Current task | None in progress (session closed) |
| Exact next task | Phase 2: add change-password + revoke-all-sessions endpoints and background session cleanup; then PostgreSQL adapter (see TODO.md P0) |

## Completed features (implemented and tested)

- C++20 backend with CMake build, vendored pinned dependencies, warnings clean.
- Async HTTP/1.1 server (Asio): keep-alive, timeouts, 16 KB head limit, 1 MiB
  body limit (configurable), 501 for chunked bodies, HEAD, parse error handling.
- Router (`:params`, 404, 405 + `Allow`), JSON error model.
- SQLite persistence with migrations (embedded at build time), transactions and
  savepoints, prepared statements everywhere.
- Registration, login (username or email), logout, session validation.
- Argon2id password hashing; opaque session tokens stored as BLAKE2b-256 hashes.
- `HttpOnly; SameSite=Lax` session cookie, optional bearer tokens, CSRF origin
  check for cookie-authenticated writes.
- Per-IP (register+login), per-account (login), and general API rate limits.
- Profile read/update (`displayName`, `bio`, `avatarColor`) and public profiles.
- Audit log for register, login success/failure, logout, profile updates.
- Static file hosting with SPA fallback and traversal protection.
- Web client: landing, sign-up, sign-in, guarded dashboard with profile editor,
  logout, 404, error states, responsive design system.
- Verified live: browser sign-up → dashboard shows the user → profile edit saved
  → logout → sign-in (wrong password error, then correct) → dashboard reloads
  persisted data. Curl flow through Vite proxy verified; production static
  serving from the C++ server on :8080 verified.

## Partially completed

- CI workflow added (`.github/workflows/ci.yml`) - not yet run on GitHub.
- Dockerfile added - not yet built (no Docker daemon in this environment).
- Security hardening: hashing, validation, limits, CSRF, rate limits, audit log
  exist; CSP, bot defence, shared limits, moderation tools are missing.
- Web tests: typecheck/build only.

## Not started

Game catalogue/discovery, creator dashboard, 3D engine, game client, Studio,
multiplayer, social (friends/chat/groups), avatar system/inventory, marketplace,
currency/payments, moderation tooling, desktop client, production deployment
and monitoring.

## Known bugs and limitations

- Rate limiting is in-memory per process; not shared across instances and reset
  on restart. Fixed-window limiter allows a burst at window boundaries.
- SQLite only: single writer, single node. PostgreSQL adapter pending.
- Account recovery and email verification do not exist; there is no email
  sending of any kind.
- Expired sessions are removed only at startup and on register/login.
- No background maintenance timers exist yet.
- Auth requests are bounded only by rate limits; the worker queue is unbounded
  (a flood of Argon2id work could queue up).
- Vite dev proxy rewrites `Origin` to `http://localhost:3000`; this is only for
  development. Production relies on same-origin or `V0_PUBLIC_ORIGIN`.
- `data/v0blox.db` in the working tree is local dev data (ignored by git).
- Browser console shows React Router v7 future-flag warnings (harmless).
- The web app was visually checked in a desktop-width layout (DOM metrics) and
  a narrow (~550 px) layout; tablet widths were not reviewed.

## Current blockers

- No root, no Docker, no PostgreSQL or Redis binaries in the development VM.
  PostgreSQL adapter, Redis-backed limits and container verification need a
  container runtime or remote instances.
- Email-based account recovery needs an email provider choice/credentials.

## Important technical decisions (see DECISIONS.md)

- ADR-001: C++20 + standalone Asio, in-house HTTP/1.1 instead of Boost.Beast.
- ADR-002: SQLite now for persistence; PostgreSQL is the production target.
- ADR-003: pinned vendored dependencies in `third_party/`.
- ADR-004: opaque session tokens, hash-at-rest, cookie + bearer.
- ADR-005: CSRF via SameSite=Lax + Origin allow-list.
- ADR-006: web client first; desktop/3D client deferred to Phase 4.
- ADR-007: in-memory fixed-window rate limiter (interim).
- ADR-008: 3D engine/client technology still OPEN.
- ADR-009: sandboxed user scripting (Luau candidate), proposed.

## Key files for the next session

- `backend/src/app/app.cpp` - route table and request glue
- `backend/src/auth/auth_service.cpp` - account/session logic
- `backend/src/db/database.cpp`, `backend/include/v0blox/db/database.hpp` - DB seam for PostgreSQL
- `db/migrations/0001_init.sql`
- `backend/tests/test_http_server.cpp` - integration test patterns
- `web/src/pages/Home.tsx`, `web/src/auth/AuthContext.tsx`, `web/src/api/client.ts`
- `TODO.md`, `ROADMAP.md`, `PROGRESS.md`

## How to run (verified this session)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build
./build/v0blox_tests
cd web && npm install && npm run build && cd ..
V0_DB_PATH=data/v0blox.db V0_STATIC_DIR=web/dist ./build/v0blox_server   # :8080
# dev: backend on :8080 + (cd web && npm run dev) on :3000 (API proxy)
```
