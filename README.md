# v0blox

v0blox is a new platform for user-created 3D games. This repository contains the
work done so far: a **C++20 backend** and a **React + TypeScript web client**,
with a tested vertical slice for accounts, sessions and profiles.

> Status: **alpha, Phase 1-2 (foundation and accounts)**. Most of the platform
> (3D engine, Studio, multiplayer, marketplace, social) is **not built yet**.
> See [ROADMAP.md](ROADMAP.md) and [CURRENT_STATUS.md](CURRENT_STATUS.md).

## What works now

- Register, sign in (username or email) and sign out.
- Persistent accounts and sessions in a SQL database.
- Session cookie (`HttpOnly`, `SameSite=Lax`) and `Authorization: Bearer` support.
- Profile: display name, bio and avatar colour (public profile endpoint too).
- Argon2id password hashing; session tokens are stored only as BLAKE2b-256 hashes.
- Server-side validation, per-IP and per-account rate limits, audit log, origin
  check on cookie-authenticated writes.
- Async HTTP/1.1 server in C++ with keep-alive, request size and timeout limits.
- Web client: landing page, sign-up, sign-in, dashboard with profile editor.
- The C++ server serves the built web client (single binary, one port).

Screenshots from the dev preview: [sign-in page](docs/screenshots/login.png),
[dashboard](docs/screenshots/dashboard-mobile.png).

## Repository layout

```
backend/        C++20 backend server (library + executable + tests)
  include/v0blox/   public headers per module
  src/              module implementations
  tests/            doctest unit and HTTP integration tests
web/            React + TypeScript web client (Vite)
db/migrations/  SQL migrations (embedded into the server at build time)
scripts/        build helpers (migration embedding)
third_party/    pinned vendored libraries (see third_party/THIRD_PARTY.md)
docs/           screenshots and supporting docs
Dockerfile      container build for the server + web client (not yet verified)
ROADMAP.md / PROGRESS.md / ARCHITECTURE.md / CHANGELOG.md / TODO.md /
CURRENT_STATUS.md / DECISIONS.md   project tracking documents
```

## Build and run

Requirements: CMake >= 3.24, Ninja (or Make), a C++20 compiler (GCC 13+),
Python 3 (for the migration embed script), Node.js 20+ and npm.

```bash
# Backend
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
./build/v0blox_tests               # 51 test cases, 1161 assertions

# Web client (production build served by the C++ server)
cd web && npm install && npm run build && cd ..

# Run the server (API + web client on http://127.0.0.1:8080)
V0_DB_PATH=data/v0blox.db V0_STATIC_DIR=web/dist ./build/v0blox_server
```

For development with hot reload:

```bash
# Terminal 1: backend on :8080
V0_DB_PATH=data/v0blox.db ./build/v0blox_server

# Terminal 2: Vite dev server on :3000, proxies /api to :8080
cd web && npm run dev
```

`V0_DEV_ALLOWED_HOSTS=host1,host2` adds allowed hostnames to the Vite dev
server (needed for cloud preview hostnames). See `.env.example` for backend
environment variables.

## Configuration (backend)

| Variable | Default | Meaning |
|----------|---------|---------|
| `V0_HOST` / `V0_PORT` | `127.0.0.1` / `8080` | Listen address |
| `V0_DB_PATH` | `data/v0blox.db` | SQLite database file |
| `V0_STATIC_DIR` | (empty) | Directory with built web client; empty disables static serving |
| `V0_PUBLIC_ORIGIN` | (empty) | Public origin allowed for cookie-authenticated writes |
| `V0_ALLOWED_ORIGINS` | local dev origins | Comma-separated extra allowed origins |
| `V0_SECURE_COOKIES` | `false` | Add `Secure` to the session cookie (HTTPS only) |
| `V0_SESSION_TTL_SECONDS` | `2592000` | Session lifetime (30 days) |
| `V0_ARGON2_MEMORY_KIB` / `V0_ARGON2_ITERATIONS` / `V0_ARGON2_PARALLELISM` | `19456` / `2` / `1` | Argon2id cost |
| `V0_RATE_LIMIT_AUTH_PER_MINUTE` | `10` | Register + login attempts per IP per minute |
| `V0_RATE_LIMIT_LOGIN_PER_ACCOUNT` | `10` | Login attempts per account per 5 minutes |
| `V0_RATE_LIMIT_API_PER_MINUTE` | `600` | All API routes per IP per minute |
| `V0_WORKERS` | `0` (auto) | Request handler worker threads |
| `V0_LOG_LEVEL` | `info` | `debug`, `info`, `warn`, `error` |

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

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md) - how the system is built
- [DECISIONS.md](DECISIONS.md) - architecture decision records
- [ROADMAP.md](ROADMAP.md) - all phases and feature status
- [CURRENT_STATUS.md](CURRENT_STATUS.md) - the single source of truth
- [PROGRESS.md](PROGRESS.md) - development session log
- [CHANGELOG.md](CHANGELOG.md) - notable changes
- [TODO.md](TODO.md) - prioritised next tasks
