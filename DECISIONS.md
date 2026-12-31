# v0blox Decisions

Architecture decision records. Newest at the bottom. Update an entry when a
decision is revisited; do not silently change course.

---

## ADR-001: C++20 backend on standalone Asio (HTTP/1.1 implemented in-house)

- **Status**: Accepted (2026-12-31)
- **Context**: TASK.MD asks for a modern C++ backend with Asio/Boost.Asio and
  Beast for HTTP/WebSocket. The development environment has GCC 13 and no Boost
  or system packages and no root access.
- **Decision**: Use C++20 with **standalone Asio** (header-only, vendored) and a
  small in-house HTTP/1.1 server (`http_server.cpp`, `http_request.cpp`,
  `http_response.cpp`) instead of Boost.Beast. Request handlers run on a worker
  pool, not on the I/O thread.
- **Why**: No Boost dependency keeps install and builds simple and fast; Asio
  gives the same async networking model and keeps the door open for WebSocket
  framing later (RFC 6455 is not part of HTTP/1.1 parsing we wrote). The HTTP
  subset we need is small and is covered by integration tests.
- **Consequences**: We own HTTP edge cases (keep-alive, size limits, timeouts,
  HEAD). HTTP/2, TLS termination and chunked request bodies are not supported;
  a reverse proxy (e.g. nginx/Caddy) is expected to terminate TLS in production.
  WebSocket support will be added on top of Asio when the realtime phase starts.

## ADR-002: SQLite for Phase 1-2 persistence, PostgreSQL adapter is the target

- **Status**: Superseded target, interim implementation (2026-12-31)
- **Context**: TASK.MD specifies PostgreSQL. The development environment has no
  PostgreSQL server or client libraries, no Docker and no root to install them.
- **Decision**: Implement persistence now on embedded **SQLite** (amalgamation
  vendored in `third_party/sqlite3`) behind repository classes
  (`UserRepository`, `SessionRepository`, `AuditLog`) and a thin `db::Database`
  wrapper. Keep SQL portable (no SQLite-only features beyond
  `AUTOINCREMENT`/`PRAGMA`), and keep transactions explicit.
- **Why**: A real, tested, working persistence layer is better than an untested
  PostgreSQL code path. The repository interfaces isolate the engine choice.
- **Consequences and migration plan**: PostgreSQL is still the production
  target. The next persistence task is a `PostgresDatabase` implementation
  (libpq/pqxx) selected by config (`V0_DATABASE_URL`), a PostgreSQL migration
  set, and running the same test suite against both engines in CI. Until then,
  SQLite is single-node only: one writer at a time, not suitable for horizontal
  scaling.

## ADR-003: Vendored, pinned third-party dependencies

- **Status**: Accepted (2026-12-31)
- **Context**: No system package manager access; builds must be reproducible.
- **Decision**: Asio 1.30.2, nlohmann/json 3.11.3, SQLite 3.46.1, Argon2
  reference 20190702 (with BLAKE2b), doctest 2.4.11 are vendored in
  `third_party/` and documented in `third_party/THIRD_PARTY.md`.
- **Consequences**: Repository is ~17 MB larger; no network needed to build.
  Upgrades are explicit file replacements with a version bump in that document.

## ADR-004: Session authentication with hashed opaque tokens

- **Status**: Accepted (2026-12-31)
- **Decision**: Opaque 256-bit random session tokens (not JWTs). Only a
  BLAKE2b-256 hash is stored in `sessions.token_hash`. The raw token is delivered
  to the web client as an `HttpOnly; SameSite=Lax` cookie named `v0_session`,
  and accepted as `Authorization: Bearer` for non-browser clients. Logout
  deletes the session row.
- **Why**: Opaque tokens can be revoked immediately and carry no user data.
  Hashed storage means a database leak does not hand over live sessions.
- **Consequences**: Every authenticated request does one indexed session lookup.
  A cache (Redis) is planned when instance count grows.

## ADR-005: Cookie CSRF protection via `SameSite=Lax` + Origin check

- **Status**: Accepted (2026-12-31)
- **Decision**: In addition to `SameSite=Lax`, any non-GET/HEAD/OPTIONS request
  that authenticates via cookie (no `Authorization` header) and carries an
  `Origin` header must match the allowed origins: `V0_PUBLIC_ORIGIN`, the
  comma-separated `V0_ALLOWED_ORIGINS`, or the request `Host`. Missing `Origin`
  (non-browser clients) is allowed. In Vite development the proxy rewrites
  `Origin` to `http://localhost:3000`, which is in the default allow-list.
- **Consequences**: No CSRF token state. If a stricter defence is needed later,
  add a double-submit token for cookie sessions.

## ADR-006: Web client first; desktop client deferred

- **Status**: **Superseded by ADR-010** (same day). The React web client was removed; the client is now native C++ for Windows.
- **Context**: TASK.MD asks for a complete cross-platform desktop client
  including a 3D game client, and a responsive website.
- **Decision**: Ship the **responsive web client** (React 18 + TypeScript +
  Vite) first as the user-facing application; it covers the website and the
  authenticated platform shell for the vertical slice. The C++ server serves the
  built assets from one origin in production. A desktop shell and the 3D game
  client are Phase 4 work.
- **Consequences**: One codebase for landing, auth and dashboard now; no native
  distribution yet.

## ADR-007: Rate limiting is in-memory per process (interim)

- **Status**: Accepted, interim (2026-12-31)
- **Decision**: Fixed-window limiter in `RateLimiter` with separate budgets:
  register+login per IP (`auth-ip:<ip>`), login per account
  (`login-acct:<identifier>`, 5-minute window), all API routes per IP.
- **Consequences**: Limits reset on restart and are not shared between multiple
  backend processes. Redis-backed counters are planned before horizontal
  scaling. Fixed windows allow a burst at a window boundary.

## ADR-008: 3D game client and engine technology (OPEN)

- **Status**: Proposed, not decided (2026-12-31)
- **Options under evaluation** (per TASK.MD):
  - **Godot 4** (C++ GDExtension, scene/editor reuse): fastest to a playable
    prototype and editor; engine core is not our own C++ codebase; integrating a
    custom authoritative C++ server works over ENet/WebSocket.
  - **Custom C++20 renderer on Vulkan + physics library**: full control and
    aligned with the C++ requirement; highest effort, longest path to usable
    graphics/editor.
  - **Unreal Engine**: strong renderer/editor, but heavy for a small team,
    licensing and customisation cost, and weak fit for a lightweight
    browser-first creator loop.
- **Leaning**: prototype the game client on a custom C++20 engine core (shared
  scene/physics/simulation code with dedicated servers), with the browser
  Studio as the primary creation surface; revisit Godot if rendering effort
  outgrows the schedule.
- **Decision needed before**: Phase 4 (3D engine and client) starts.

## ADR-009: User scripting via sandboxed VM (proposed)

- **Status**: Proposed (2026-12-31)
- **Decision direction**: Evaluate Luau (or a similar sandboxed Lua dialect)
  for user-created game logic, executed on the dedicated game server with limits
  on CPU time, memory and API access. User content must never execute native
  code on the platform backend.

## ADR-010: Native C++ Windows client replaces the web client

- **Status**: Accepted (2026-12-31, session 2). Supersedes ADR-006 / ADR-007 context for the client.
- **Context**: The project owner asked for the whole product in C++ ("not a web
  client") and for both apps to run as Windows `.exe` files. TASK.MD asks for a
  C++-based platform and a cross-platform desktop client.
- **Decision**: Remove the React/TypeScript web client (`web/`) and ship a
  **native Win32 GUI client** written in C++20 (`client/win32/main.cpp`), built
  on a platform-neutral C++ API client core (`v0blox_client_core`: Asio HTTP/1.1
  + JSON). The backend stays C++20 and gains Windows support so it also builds
  as `v0blox_server.exe`.
- **Why Win32 instead of Qt / Dear ImGui / Electron-style shells**: no extra
  dependency or DLLs, small statically linked `.exe`, direct use of standard
  Windows controls, and it cross-compiles with MinGW-w64. Qt would need a full
  Windows Qt SDK; Dear ImGui needs a renderer backend (OpenGL/D3D) for little
  gain at this UI size.
- **Why the client core is separate**: the same C++ networking/JSON code is
  tested on Linux against the real server (`client/tests`), while only the
  Win32 window layer is Windows-specific.
- **Session transport in the client**: the server API is unchanged. The client
  reads the `v0_session` cookie from `Set-Cookie` on register/login and sends
  it as `Authorization: Bearer <token>` afterwards; the token stays in memory.
- **Consequences**: the product now has no website (the server keeps optional
  static hosting for a future site). The client is Windows-only for now; the
  earlier web UI screenshots were removed. Win32 UI code was compiled but not
  executed in the Linux development VM (no Windows/Wine) - see ADR-011.

## ADR-011: Windows build via MinGW-w64 cross-compilation; static runtime

- **Status**: Accepted (2026-12-31, session 2)
- **Context**: The development VM is Linux with no root and no Windows. The
  project owner wants Windows `.exe` files now.
- **Decision**: Add CMake support for Windows (`WIN32` defs/libs, Win32 GUI
  subsystem target, `-static` for MinGW) and a toolchain file
  `cmake/toolchains/mingw-w64.cmake`. Verified with **llvm-mingw 20261215**
  (clang 23, UCRT) cross-compiling both `v0blox_server.exe` and
  `v0blox_client.exe`; `scripts/build-windows.sh` wraps this. A native Windows
  build with MSVC or MinGW is supported by the CMake files but not tested here.
- **Portability changes needed**: CSPRNG (`BCryptGenRandom`), UTC time
  (`gmtime_s`/`_mkgmtime`), console stop handling (`SetConsoleCtrlHandler`
  instead of `asio::signal_set`), automatic creation of the database folder.
- **Consequences**: both `.exe` files import only system DLLs. The `.exe`
  files were **not executed** in this environment. The first real Windows
  session must smoke-test: server start, client sign-up/sign-in, profile
  save, sign-out, and the Argon2 timing.

## ADR-012: Client transport is plain HTTP for now (TLS pending)

- **Status**: Accepted, interim (2026-12-31, session 2)
- **Decision**: `ApiClient` supports `http://host[:port][/path]` only, with a
  15 s timeout. No TLS library is vendored yet.
- **Consequences**: fine for local/LAN play and development. Before any public
  deployment the client must support TLS (options: Windows Schannel, or
  vendored OpenSSL/mbedTLS) and login should reject plain HTTP for remote hosts.

---

## Environment decisions (this session, not ADRs)

- **Build tools**: the VM had no `cmake`/`ninja`; official CMake 3.30.5 and
  Ninja 1.12.1 binaries were installed under `~/.local` (not in the repo).
  The project itself only requires CMake >= 3.24 + Ninja/Make at build time.
- **Test runner**: doctest (vendored single header) instead of GoogleTest
  (no system package; single header, fast compile).
