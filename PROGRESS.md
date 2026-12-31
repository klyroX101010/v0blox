# v0blox Progress Log

Chronological log of development sessions. Newest entries at the bottom.

---

## Session 1 - 2026-12-31

**Phase**: 1 (Foundation) completed for the vertical slice; 2 (Auth and accounts) started.

### Tasks completed

1. Inspected the development environment: GCC 13.3, Node 24, npm, Python 3.12,
   network access; no cmake, ninja, Boost, PostgreSQL, Redis, Docker or root.
   Installed CMake 3.30.5 and Ninja 1.12.1 binaries under `~/.local`.
2. Vendored pinned dependencies (Asio 1.30.2, nlohmann/json 3.11.3, SQLite
   3.46.1, Argon2 reference 20190702, doctest 2.4.11) in `third_party/`.
3. Created the CMake build: static libs for SQLite and Argon2, `v0blox_core`
   library, `v0blox_server` executable, `v0blox_tests` test binary, build-time
   embedding of SQL migrations.
4. Implemented backend core: config, logger, ApiError model, util (base64url,
   CSPRNG tokens, BLAKE2b-256, ISO-8601), validation, rate limiter, thread pool.
5. Implemented database layer: SQLite wrapper with prepared statements and
   nested transactions, migration runner, migration `0001_init` (users,
   sessions, audit_log).
6. Implemented auth and users: Argon2id `PasswordHasher`, session repository
   (hashed tokens), user repository/service, `AuthService`
   (register/login/logout/authenticate), audit log.
7. Implemented HTTP layer: request head parser (limits, validation), router
   with path parameters, response serializer with security headers, async
   Asio HTTP/1.1 server (keep-alive, timeouts, worker pool, HEAD, error paths).
8. Implemented `App`: API routes, cookie/bearer auth, CSRF origin check, rate
   limits, JSON body parsing, static file hosting with SPA fallback and
   traversal protection, access logging, health endpoint.
9. Wrote backend tests: 51 test cases / 1161 assertions across 4 suites
   (util, password, database/repositories, auth services, HTTP integration).
10. Built the web client: landing, register, login, guarded dashboard with
    profile editor, 404; auth context; typed API client; design system CSS.
11. Ran the full stack locally: backend on :8080 (serving `web/dist`), Vite dev
    on :3000 with `/api` proxy; verified in a real browser (register, dashboard
    shows the new user, profile edit saves and persists, logout, sign-in).
12. Wrote project docs and tracking files, README, `.env.example`, `.gitignore`,
    `Dockerfile`, GitHub Actions workflow.

### Files created

- Build/tooling: `CMakeLists.txt`, `scripts/embed_migrations.py`,
  `third_party/THIRD_PARTY.md`, `db/migrations/0001_init.sql`, `Dockerfile`,
  `.github/workflows/ci.yml`, `.gitignore`, `.env.example`, `README.md`
- Backend headers: `backend/include/v0blox/` (app, audit, auth, core, db, http,
  users)
- Backend sources: `backend/src/core/{config,logger,util,validation,rate_limiter,thread_pool}.cpp`,
  `backend/src/db/{database,migrations}.cpp`,
  `backend/src/auth/{password,session_repository,auth_service}.cpp`,
  `backend/src/users/{user_repository,user_service}.cpp`,
  `backend/src/audit/audit_log.cpp`,
  `backend/src/http/{http_request,http_response,router,http_server}.cpp`,
  `backend/src/app/{app,static_files}.cpp`, `backend/src/main.cpp`
- Backend tests: `backend/tests/{test_main,test_core,test_password,test_database,test_auth_service,test_http_server}.cpp`,
  `backend/tests/test_helpers.hpp`
- Web: `web/package.json`, `web/package-lock.json`, `web/tsconfig.json`,
  `web/vite.config.ts`, `web/index.html`, `web/public/favicon.svg`,
  `web/src/{main.tsx,App.tsx,styles.css}`, `web/src/api/client.ts`,
  `web/src/auth/AuthContext.tsx`, `web/src/components/{Logo,Avatar,Spinner,AuthLayout,RequireAuth}.tsx`,
  `web/src/pages/{Landing,Login,Register,Home,NotFound}.tsx`
- Docs: `ROADMAP.md`, `PROGRESS.md`, `ARCHITECTURE.md`, `CHANGELOG.md`,
  `TODO.md`, `CURRENT_STATUS.md`, `DECISIONS.md`,
  `docs/screenshots/{login.png,dashboard-mobile.png}`
- Vendored: `third_party/{asio,nlohmann,sqlite3,argon2,doctest}`

### Tests performed and results

- `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build`
  -> built with no warnings (`-Wall -Wextra -Wpedantic -Wshadow`).
- `./build/v0blox_tests` -> **51 / 51 test cases, 1161 / 1161 assertions passed**
  (first two runs had 2 failing cases: auth rate-limit test expected a shared
  register/login IP budget, and `/` did not serve index.html without an `Accept`
  header; both fixed in code, plus a HEAD body bug in the test client).
- `cd web && npm run build` -> `tsc --noEmit` clean, Vite production build OK
  (46 modules).
- Live check with curl through the Vite proxy: health 200, register 201 with
  `Set-Cookie: v0_session=...; HttpOnly; SameSite=Lax`, session 200, profile
  PATCH 200 (persisted, visible via public profile), static serving on :8080
  (`/` 200 text/html, `/home` SPA fallback 200).
- Browser check (cloud browser against the preview URL): landing renders;
  created account `nova_player` via the sign-up form -> redirected to `/home`
  with "Welcome back, Nova Player"; edited bio and avatar colour -> "Profile
  saved" alert, public API returns the new bio/colour; Sign out -> landing and
  session 401; sign in with wrong password -> "Incorrect login or password.";
  sign in with correct password -> dashboard shows persisted bio. Console
  showed only expected `401` from the initial session probe (logged out) and
  React Router v7 future-flag warnings.
- Not verified: Dockerfile build (no Docker), GitHub Actions run (no runner),
  PostgreSQL/Redis adapters (not implemented).

### Problems encountered and solutions

- `pip install cmake ninja` refused (externally managed environment) -> used
  official prebuilt CMake/Ninja binaries under `~/.local`.
- Missing `encoding.h` from the Argon2 vendor copy -> copied from the pinned
  archive; build succeeded.
- GCC rejected `Params params = {}` default argument for a nested struct with
  default member initialisers -> replaced with two constructors.
- Vite dev server returned 403 for the cloud preview hostname and Vite 5.4.21
  has no env var for extra allowed hosts -> `vite.config.ts` reads
  `V0_DEV_ALLOWED_HOSTS` and sets `server.allowedHosts` from it.

### Remaining work

See `TODO.md` and `ROADMAP.md`. Highest priority: finish Phase 2 account
features (change password, revoke all sessions, background session cleanup),
then the PostgreSQL adapter and Phase 3 game catalogue.

---

Format for new entries:

```
## Session N - YYYY-MM-DD

**Phase**: ...
### Tasks completed
### Files created / Files modified
### Features implemented
### Tests performed and results
### Problems encountered and solutions
### Remaining work
```
