# v0blox

v0blox is a new platform for user-created 3D games. Everything in this
repository is **C++20**: a backend server and a native Windows desktop client
(Win32 GUI), plus tests.

> Status: **alpha, Phase 1-2 (foundation and accounts)**. Most of the platform
> (3D engine, Studio, multiplayer, marketplace, social) is **not built yet**.
> See [ROADMAP.md](ROADMAP.md) and [CURRENT_STATUS.md](CURRENT_STATUS.md).

## The two apps

| App | File | What it is |
|-----|------|------------|
| Server | `v0blox_server.exe` | C++20 HTTP/JSON API, SQLite storage, Argon2id passwords, sessions |
| Client | `v0blox_client.exe` | Native Windows desktop app (Win32 GUI): sign in, create account, dashboard, profile editor |

Both link the C++ runtime statically and need only standard Windows DLLs
(KERNEL32, USER32, GDI32, WS2_32, MSWSOCK, bcrypt, UCRT). No installer.

## What works now

- Register, sign in (username or email) and sign out from the Windows client.
- Persistent accounts and sessions in a SQL database (`data\v0blox.db`).
- Profile: display name, bio and avatar colour, with a live avatar preview.
- Argon2id password hashing; session tokens are stored only as BLAKE2b-256 hashes.
- Server-side validation, per-IP and per-account rate limits, audit log, origin
  check on cookie-authenticated writes.
- Async HTTP/1.1 server in C++ with keep-alive, request size and timeout limits.
- The client shows server errors next to the form and field-level messages.

## Repository layout

```
backend/        C++20 backend server (library + executable + tests)
client/         C++20 desktop client
  include/        API client (http:// + JSON), platform neutral
  src/            API client implementation (Asio)
  win32/          Win32 GUI app (main.cpp, app.rc, app.manifest, app.ico)
  tests/          API client integration tests against the real server
db/migrations/  SQL migrations (embedded into the server at build time)
scripts/        build helpers (Windows cross build, migration embedding)
cmake/          CMake toolchain file for MinGW-w64 cross builds
third_party/    pinned vendored libraries (see third_party/THIRD_PARTY.md)
Dockerfile      container build for the Linux server (not yet verified)
ROADMAP.md / PROGRESS.md / ARCHITECTURE.md / CHANGELOG.md / TODO.md /
CURRENT_STATUS.md / DECISIONS.md   project tracking documents
```

## Build the Windows .exe files

### Option A: on Linux, cross-compiled with MinGW-w64 (verified in this repo)

Requirements: CMake >= 3.24, Ninja, Python 3, and a MinGW-w64 toolchain
(llvm-mingw, or `g++-mingw-w64-x86-64` on Debian/Ubuntu).

```bash
# llvm-mingw users: put its bin directory on PATH (or pass it as argument)
scripts/build-windows.sh [toolchain-bin-dir]

# Outputs:
#   build-windows/v0blox_server.exe
#   build-windows/v0blox_client.exe
```

Manual equivalent:

```bash
export PATH=/path/to/mingw/bin:$PATH
cmake -S . -B build-windows -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows --target v0blox_server v0blox_client
```

### Option B: directly on Windows

Requirements: Visual Studio 2022 (MSVC) or MinGW-w64 (MSYS2 / winlibs), plus
CMake >= 3.24, Ninja, Python 3.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
# build\v0blox_server.exe and build\v0blox_client.exe
```

A native Windows build has **not** been run by the development VM; only the
MinGW-w64 cross build was done there. See `CURRENT_STATUS.md`.

## Build and test on Linux (development)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build              # v0blox_server (Linux) + tests
./build/v0blox_tests             # 55 test cases, 1217 assertions
```

## Run

1. Start the server (console window, listens on `127.0.0.1:8080`):
   `v0blox_server.exe`
2. Start the client: `v0blox_client.exe`
3. In the client, keep the server URL `http://127.0.0.1:8080` (or enter the
   address of another server) and create an account.

The client also reads `V0_SERVER_URL` at startup. The client uses plain
`http://`; TLS (`https://`) is not supported yet.

## Configuration (server)

| Variable | Default | Meaning |
|----------|---------|---------|
| `V0_HOST` / `V0_PORT` | `127.0.0.1` / `8080` | Listen address (use `0.0.0.0` to accept clients from other machines) |
| `V0_DB_PATH` | `data/v0blox.db` | SQLite database file (folders are created) |
| `V0_STATIC_DIR` | (empty) | Optional folder for static files; unused (no website yet) |
| `V0_PUBLIC_ORIGIN` / `V0_ALLOWED_ORIGINS` | local dev origins | Origin allow-list for cookie-authenticated writes |
| `V0_SECURE_COOKIES` | `false` | Add `Secure` to the session cookie (HTTPS only) |
| `V0_SESSION_TTL_SECONDS` | `2592000` | Session lifetime (30 days) |
| `V0_ARGON2_MEMORY_KIB` / `V0_ARGON2_ITERATIONS` / `V0_ARGON2_PARALLELISM` | `19456` / `2` / `1` | Argon2id cost |
| `V0_RATE_LIMIT_AUTH_PER_MINUTE` | `10` | Register + login attempts per IP per minute |
| `V0_RATE_LIMIT_LOGIN_PER_ACCOUNT` | `10` | Login attempts per account per 5 minutes |
| `V0_RATE_LIMIT_API_PER_MINUTE` | `600` | All API routes per IP per minute |
| `V0_WORKERS` | `0` (auto) | Request handler worker threads |
| `V0_LOG_LEVEL` | `info` | `debug`, `info`, `warn`, `error` |

Client: `V0_SERVER_URL` (default `http://127.0.0.1:8080`).

## API (v1)

| Method | Path | Description |
|--------|------|-------------|
| `GET` | `/api/v1/health` | Service and database health |
| `POST` | `/api/v1/auth/register` | Create account. Body: `email`, `username`, `password`, `displayName?`. Sets session cookie. `201` |
| `POST` | `/api/v1/auth/login` | Body: `login` (username or email), `password`. Sets session cookie. `200` |
| `POST` | `/api/v1/auth/logout` | Revoke current session, clear cookie. `204` |
| `GET` | `/api/v1/auth/session` | Current user + session expiry. `401` when signed out |
| `GET` | `/api/v1/users/me` | Current user (cookie or bearer token) |
| `PATCH` | `/api/v1/users/me` | Update `displayName`, `bio`, `avatarColor` |
| `GET` | `/api/v1/users/:username` | Public profile |

Errors use one shape: `{ "error": { "code": "...", "message": "...", "fields": { ... }? } }`.
The desktop client reads the `v0_session` cookie from the login/register
response and sends it as `Authorization: Bearer <token>` on later calls.

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md) - how the system is built
- [DECISIONS.md](DECISIONS.md) - architecture decision records (including the move from web client to native C++)
- [ROADMAP.md](ROADMAP.md) - all phases and feature status
- [CURRENT_STATUS.md](CURRENT_STATUS.md) - the single source of truth
- [PROGRESS.md](PROGRESS.md) - development session log
- [CHANGELOG.md](CHANGELOG.md) - notable changes
- [TODO.md](TODO.md) - prioritised next tasks
