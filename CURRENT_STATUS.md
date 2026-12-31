# v0blox - Current Status

Single source of truth for the project state. Last updated: **2026-12-31**
(end of session 3).

## Snapshot

| Field | Value |
|-------|-------|
| Current phase | **Phase 1 complete (for the vertical slice); Phase 2 in progress** |
| Overall estimated completion | **~8%** of the full TASK.MD vision (Phase 1 ~90%, Phase 2 ~40%, Phase 3 ~10%, Phases 4-10: 0%) |
| Applications | `v0blox_server.exe` (C++20, console) and `v0blox_client.exe` (C++20, Win32 GUI) - both built by the MinGW-w64 cross build. No web client. |
| Build status | Linux backend + tests: clean, no warnings. Windows cross build (llvm-mingw): both `.exe` files build with no warnings, static runtime, only system DLL imports |
| Test status | Linux: **55/55 test cases, 1217/1217 assertions pass** (includes 4 new cases driving the C++ API client against the real server). Windows `.exe` files: **built, not executed** (no Windows/Wine in the VM) |
| Last completed task | GUI improvements for the Windows client (v0.3.0): sidebar layout, owner-drawn buttons, rounded cards and fields, app icon, busy states |
| Current task | None in progress (session closed) |
| Exact next task | Smoke-test `v0blox_server.exe` and `v0blox_client.exe` on a real Windows machine; then Phase 2 change-password + revoke-all-sessions (see TODO.md P0) |

## Completed features (implemented and tested)

- **Server (C++20)**: async HTTP/1.1 on Asio (keep-alive, timeouts, 16 KB head
  limit, 1 MiB body limit, 501 for chunked bodies, HEAD, parse errors), router
  with `:params` and 404/405, JSON error model, structured UTC logger, config
  from environment, worker thread pool.
- **Persistence**: SQLite with thread-safe wrapper, prepared statements,
  transactions/savepoints, embedded versioned migrations (`0001_init`: users,
  sessions, audit_log), automatic creation of the database folder.
- **Accounts**: register, login (username or email), logout, session check;
  Argon2id hashing; opaque 256-bit session tokens stored as BLAKE2b-256 hashes;
  `HttpOnly; SameSite=Lax` cookie + bearer token support; CSRF origin check;
  per-IP and per-account rate limits; audit log; dummy-hash timing equalisation.
- **Profiles**: display name, bio, avatar colour (upper-case hex), public profile endpoint.
- **C++ client core** (`v0blox_client_core`, platform neutral): HTTP/1.1
  transport over Asio with 15 s timeout; register, login, logout, session, me,
  update profile, public profile; typed errors with field messages; reads the
  session token from the `Set-Cookie` header and sends it as a bearer token.
- **Windows client** (`client/win32/main.cpp`, Win32 GUI, v0.3.0):
  - Sidebar with painted brand mark, tagline + feature list (account screens);
    user card (avatar, display name, @username), navigation list with "Soon"
    items and Sign out button (dashboard).
  - Owner-drawn buttons with hover, pressed, focus and disabled states:
    gradient primary buttons, dark bordered secondary buttons, link-style text
    buttons; busy labels while a request runs.
  - Rounded input fields with accent focus ring, rounded profile and account
    cards, circular colour swatches with selection/hover rings.
  - App icon in title bar and taskbar (`client/win32/app.ico`), dark theme,
    inline errors, Enter submits, Tab navigation, Esc returns to sign in.
- **Windows server**: the same backend builds as `v0blox_server.exe` with
  Windows CSPRNG, UTC time, Ctrl+C/close handling.
- **Build**: CMake with Windows extras, MinGW-w64 toolchain file,
  `scripts/build-windows.sh`, static runtime for MinGW.

## Partially completed

- Win32 GUI client: compiled and linked as a GUI `.exe` (v0.3.0 drawing code
  included); **not run or viewed on Windows** in the dev VM. First Windows
  session must verify the look and behaviour.
- Native Windows build with MSVC or MinGW-on-Windows: CMake supports it, not tried.
- CI workflow: Linux backend job + Windows cross-build job (not yet run on GitHub).
- Dockerfile for the Linux server: not yet built.
- Security hardening: hashing, validation, limits, CSRF, rate limits, audit log
  exist; TLS for the client, CSP (static hosting), bot defence, shared limits,
  moderation tools are missing.

## Not started

Game catalogue/discovery, creator dashboard, 3D engine, game client rendering,
Studio, multiplayer, social (friends/chat/groups), avatar system/inventory,
marketplace, currency/payments, moderation tooling, website, production
deployment and monitoring.

## Known bugs and limitations

- The client uses plain `http://` only (no TLS yet, ADR-012). Do not expose the
  server directly to the internet without a TLS tunnel/proxy.
- Client network calls are synchronous on the UI thread (wait cursor shown).
  A slow or unreachable server can freeze the window for up to 15 s.
- Client window layout uses fixed pixels at 96 DPI without per-monitor DPI
  awareness; high-DPI displays rely on Windows scaling (text may look soft).
- Client session token is kept in memory only: closing the client signs you out.
- Rate limiting is in-memory per process (not shared, resets on restart; fixed
  windows allow boundary bursts).
- SQLite only: single writer, single node. PostgreSQL adapter pending.
- Account recovery and email verification do not exist; there is no email sending.
- Expired sessions are removed only at startup and on register/login.
- Auth worker queue is unbounded (flood of Argon2id work could queue up).
- SQLite file `data/v0blox.db` in the working tree is local dev data (ignored by git).

## Current blockers

- No Windows machine and no Wine in the development VM: the `.exe` files could
  only be cross-compiled, not executed. GUI behaviour needs a real Windows session.
- No root, no Docker, no PostgreSQL or Redis binaries in the VM: PostgreSQL
  adapter, Redis-backed limits and container verification need a container
  runtime or remote instances.
- Email-based account recovery needs an email provider choice/credentials.

## Important technical decisions (see DECISIONS.md)

- ADR-001: C++20 + standalone Asio, in-house HTTP/1.1 instead of Boost.Beast.
- ADR-002: SQLite now for persistence; PostgreSQL is the production target.
- ADR-003: pinned vendored dependencies in `third_party/`.
- ADR-004: opaque session tokens, hash-at-rest, cookie + bearer.
- ADR-005: CSRF via SameSite=Lax + Origin allow-list.
- ADR-006: (superseded) web client first.
- ADR-007: in-memory fixed-window rate limiter (interim).
- ADR-008: 3D engine technology still OPEN.
- ADR-009: sandboxed user scripting (Luau candidate), proposed.
- **ADR-010: native C++ Windows client (Win32 GUI) replaces the web client.**
- **ADR-011: Windows build via MinGW-w64 cross-compilation, static runtime.**
- **ADR-012: client transport is plain HTTP for now (TLS pending).**

## Key files for the next session

- `client/win32/main.cpp` - Win32 GUI (screens, owner-drawn controls, actions)
- `client/win32/app.ico`, `scripts/make_icon.py` - app icon and its generator
- `client/src/api_client.cpp`, `client/src/http_transport.cpp` - client networking
- `backend/src/app/app.cpp` - route table and request glue
- `backend/src/auth/auth_service.cpp` - account/session logic
- `backend/src/db/database.cpp`, `backend/include/v0blox/db/database.hpp` - DB seam for PostgreSQL
- `client/tests/test_client.cpp`, `backend/tests/test_http_server.cpp` - test patterns
- `scripts/build-windows.sh`, `cmake/toolchains/mingw-w64.cmake`
- `TODO.md`, `ROADMAP.md`, `PROGRESS.md`

## How to build (verified this session)

```bash
# Linux backend + tests
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build
./build/v0blox_tests

# Windows executables from Linux (llvm-mingw under ~/.local/opt here)
scripts/build-windows.sh
# -> build-windows/v0blox_server.exe, build-windows/v0blox_client.exe
```
