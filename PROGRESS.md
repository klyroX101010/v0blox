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

## Session 2 - 2026-12-31

**Phase**: 1 (Foundation) - native C++ client and Windows executables.

**Trigger**: The project owner asked why the client was a web app, asked for the
client to be fully C++, and asked that both apps run as Windows `.exe` files.

### Tasks completed

1. Removed the React/TypeScript web client (`web/`, web screenshots, Vite dev
   setup). ADR-006 marked superseded; ADR-010 records the native client choice.
2. Made the C++ backend portable to Windows: `BCryptGenRandom` for random
   bytes, `gmtime_s`/`_mkgmtime` for UTC time, `SetConsoleCtrlHandler` for
   Ctrl+C/close in `main.cpp` (`asio::signal_set` is POSIX-only), automatic
   creation of the database folder.
3. Installed llvm-mingw 20261215 (clang 23, UCRT) under `~/.local/opt` (outside
   the repo) as the Windows cross toolchain.
4. CMake: Windows compile definitions and system libraries (`ws2_32`,
   `mswsock`, `bcrypt`), static runtime for MinGW, `client` targets, MSVC-safe
   warning flags; toolchain file `cmake/toolchains/mingw-w64.cmake` and
   `scripts/build-windows.sh`.
5. Wrote the C++ client core (`v0blox_client_core`): `http_transport` (Asio
   async connect/write/read with 15 s timeout, reads `Set-Cookie: v0_session`)
   and `ApiClient` (register, login, logout, session, me, update profile,
   public profile, typed errors with field messages).
6. Wrote the native Win32 GUI client (`client/win32/main.cpp`, `app.rc`,
   `app.manifest`): sign in, create account, dashboard (avatar preview, display
   name, bio, avatar colour with swatches, save, sign out, account facts),
   error display, Enter-to-submit, Tab navigation, dark theme.
7. Added client integration tests (`client/tests/test_client.cpp`) against the
   real in-process server; Linux build now 55 test cases / 1217 assertions.
8. Cross-compiled `v0blox_server.exe` (console) and `v0blox_client.exe` (GUI);
   verified they are PE32+ x86-64 files that import only system DLLs.
9. Updated Dockerfile, CI workflow, README, `.env.example`, `.gitignore`, and
   the tracking documents.

### Files created

- `client/include/v0blox/client/api_client.hpp`,
  `client/include/v0blox/client/http_transport.hpp`,
  `client/src/api_client.cpp`, `client/src/http_transport.cpp`,
  `client/win32/main.cpp`, `client/win32/app.manifest`, `client/win32/app.rc`,
  `client/tests/test_client.cpp`
- `cmake/toolchains/mingw-w64.cmake`, `scripts/build-windows.sh`
- Build outputs (ignored by git): `build-windows/v0blox_server.exe` (3.4 MB),
  `build-windows/v0blox_client.exe` (1.2 MB)

### Files modified

- `CMakeLists.txt`, `backend/src/core/util.cpp`, `backend/src/core/logger.cpp`,
  `backend/src/db/database.cpp`, `backend/src/main.cpp`
- `Dockerfile`, `.github/workflows/ci.yml`, `.gitignore`, `.env.example`,
  `README.md`, `ARCHITECTURE.md`, `DECISIONS.md`, `ROADMAP.md`, `CHANGELOG.md`,
  `TODO.md`, `CURRENT_STATUS.md`, `PROGRESS.md`

### Files removed

- `web/` (entire React web client and node_modules), `docs/screenshots/`

### Tests performed and results

- Linux: `cmake --build build` clean; `./build/v0blox_tests` -> **55/55 test
  cases, 1217/1217 assertions pass** (4 new cases for the C++ API client
  against the real server: register/session/profile/logout/login flow, field
  errors, unreachable/invalid server).
- Windows cross build (llvm-mingw): `v0blox_server.exe` and `v0blox_client.exe`
  build with no warnings. `file` reports PE32+ x86-64; subsystem GUI for the
  client, console for the server. `llvm-objdump -p` shows imports only from
  KERNEL32, USER32, GDI32, WS2_32, MSWSOCK, bcrypt and UCRT API sets.
- Not verified: the `.exe` files were **not executed** (Linux VM has no
  Windows and no Wine). The Win32 UI was not seen on screen. A native MSVC /
  MinGW-on-Windows build was not tried. Docker and GitHub Actions not run.

### Problems encountered and solutions

- `pip install` unusable for toolchains -> downloaded the official llvm-mingw
  release tarball.
- Backend used POSIX-only `getrandom`, `gmtime_r`, `timegm` and
  `asio::signal_set` -> added `_WIN32` code paths and verified by cross build.
- First Win32 draft created dynamic static texts and the avatar without control
  ids (so they could not be updated) -> fixed ids/avatar creation before the
  first Windows build; only one sign-compare warning remained and was fixed.

### Remaining work

- Run `v0blox_server.exe` and `v0blox_client.exe` on a real Windows machine and
  smoke-test the GUI (see TODO.md P0).
- Then continue with the previous next task: Phase 2 change-password and
  revoke-all-sessions, PostgreSQL adapter.

---

## Session 3 - 2026-12-31

**Phase**: 1 (Foundation) - GUI improvements for the Windows client.

**Trigger**: Project owner asked to improve the GUI.

### Tasks completed

1. Redesigned the Win32 client layout: 880x700 window with a 268 px sidebar.
   Sidebar has a painted brand mark, tagline + feature list on the account
   screens, and on the dashboard a user card, navigation list with "Soon" items
   and the Sign out button.
2. Owner-drawn buttons (`BS_OWNERDRAW` + WM_DRAWITEM): gradient primary buttons
   via `GradientFill` (msimg32), dark bordered secondary buttons, link-style
   text buttons with hover underline; hover/pressed/focus/disabled states.
   Added a button-subclass wndproc to track hover (TrackMouseEvent).
3. Custom-painted input fields: borderless edits inside rounded frames drawn by
   the window, accent focus ring driven by EN_SETFOCUS/EN_KILLFOCUS; rounded
   profile and account cards on the dashboard.
4. Circular colour swatches with selection and hover rings; larger avatar.
5. Generated an app icon (`scripts/make_icon.py` -> `client/win32/app.ico`,
   256x256 PNG-in-ICO) and embedded it in app.rc; window uses it for the title
   bar and taskbar. File version bumped to 0.3.0.
6. Busy labels on submit buttons ("Signing in...", "Creating account...",
   "Saving...", "Signing out...") with the button disabled and wait cursor;
   Esc on the create-account screen goes back to sign in.
7. Window uses WS_CLIPCHILDREN and paints background, sidebar, cards, field
   frames, brand and footer in WM_PAINT.

### Files created

- `client/win32/app.ico`, `scripts/make_icon.py`

### Files modified

- `client/win32/main.cpp` (full UI rewrite; logic/actions kept)
- `client/win32/app.rc` (icon resource, version 0.3.0)
- `CMakeLists.txt` (msimg32, app.ico source)
- `CHANGELOG.md`, `PROGRESS.md`, `CURRENT_STATUS.md`, `README.md`, `ARCHITECTURE.md`

### Tests performed and results

- Linux build: clean; `./build/v0blox_tests` -> 55/55 cases, 1217/1217 assertions
  pass (client core unchanged).
- Windows cross build (llvm-mingw): `v0blox_client.exe` and `v0blox_server.exe`
  build with no warnings. Client imports GDI32, USER32, MSIMG32, WS2_32,
  KERNEL32 and UCRT API sets only. `llvm-readobj --coff-resources` shows ICON,
  GROUP_ICON, VERSIONINFO and MANIFEST resources in the client.
- Not verified: the `.exe` was not run (no Windows/Wine in the VM). The new
  drawing code (gradients, rounded frames, hover states, layout coordinates)
  has not been seen on screen and needs a visual check on Windows.

### Remaining work

- Visual smoke test of `v0blox_client.exe` on Windows (layout, icon, hover,
  focus rings, busy labels, DPI scaling at 125%/150%).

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
