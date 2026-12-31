# v0blox Roadmap

Legend: `[x]` Completed and tested, `[~]` In progress, `[ ]` Not started,
`[!]` Blocked (reason below).

Last updated: 2026-12-31 (end of session 1).

Completion numbers are estimates of **working, tested** functionality.

## Phase 1 - Foundation  (about 85%)

- [x] Repository structure (`backend/`, `web/`, `db/`, `scripts/`, `third_party/`, `docs/`)
- [x] CMake build system (C++20, Ninja/Make, vendored deps, warnings enabled)
- [x] C++ backend foundation: config, structured logger, error model, worker pool
- [x] HTTP/1.1 server on Asio + router + static file hosting
- [x] Database setup: migration runner, embedded SQL migrations, repositories
- [x] Initial web client application (Vite + React + TypeScript, design system)
- [~] CI/CD: GitHub Actions workflow added (`.github/workflows/ci.yml`), not yet run on GitHub
- [~] Container build: `Dockerfile` added, not yet built/verified (no Docker in dev env)
- [ ] Desktop client shell
- [ ] Production monitoring and structured log shipping

## Phase 2 - Authentication and accounts  (about 40%)

- [x] Registration with server-side validation (`POST /api/v1/auth/register`)
- [x] Login with username or email (`POST /api/v1/auth/login`)
- [x] Logout and session revocation (`POST /api/v1/auth/logout`)
- [x] Session management (`GET /api/v1/auth/session`), expiry, hashed tokens
- [x] Argon2id password hashing
- [x] User profiles: display name, bio, avatar colour, public profile endpoint
- [x] Audit log for register/login/logout/profile updates
- [x] Rate limiting on auth endpoints and all API routes
- [ ] Account recovery (password reset by email) - needs an email provider
- [ ] Email verification
- [ ] Change password / sign out of all devices
- [ ] Background session cleanup (currently cleaned on startup and login)
- [ ] Profile picture upload
- [ ] Privacy settings
- [ ] 3D avatar / clothing / accessories (Phase 7 system, avatar colour only for now)

## Phase 3 - Core platform  (about 10%)

- [x] Landing page (what is live vs roadmap, honest labels)
- [x] Registration and sign-in pages
- [x] Authenticated home/dashboard shell with profile editor
- [x] API integration (session hydration, error handling, per-field errors)
- [ ] Game catalogue: tables, API, discovery page
- [ ] Game detail pages
- [ ] Public creator profiles on the website
- [ ] Creator dashboard
- [ ] Marketplace pages
- [ ] Community pages (groups)

## Phase 4 - 3D engine and client  (0%)

- [ ] Engine technology decision (ADR-008, open)
- [ ] Rendering, camera, scene management
- [ ] Physics and collision
- [ ] Player controller
- [ ] Terrain, lighting, materials
- [ ] Asset importing and audio
- [ ] Game saving/loading

## Phase 5 - Multiplayer  (0%)

- [ ] WebSocket gateway and realtime protocol
- [ ] Dedicated authoritative game servers
- [ ] Player synchronisation, client prediction, reconciliation, interpolation
- [ ] Matchmaking, server discovery, instance management
- [ ] Reconnection, anti-cheat, server monitoring
- [ ] Redis-backed shared state; PostgreSQL adapter for production
- [!] Shared Redis/PostgreSQL adapters are blocked in this dev environment
      (no server binaries, no Docker, no root). They can be developed and
      verified once a container runtime or remote instance is available.

## Phase 6 - Game creation studio  (0%)

- [ ] Project creation/opening
- [ ] 3D viewport, scene hierarchy, inspector, asset browser, properties panel
- [ ] Object placement/transform tools, terrain, lights, sounds, asset import
- [ ] Script editor and console with sandboxed scripting (ADR-009)
- [ ] Play/stop testing, save, publish

## Phase 7 - Avatars and social  (0%)

- [ ] Avatar system and inventory
- [ ] Friends, requests, blocking
- [ ] Private messaging and chat with filtering
- [ ] Groups and communities
- [ ] Notifications, user presence

## Phase 8 - Marketplace and economy  (0%)

- [ ] Virtual currency with atomic server-side transactions
- [ ] Item marketplace listings and ownership
- [ ] Creator earnings, payouts, transaction history
- [ ] Refund and dispute handling
- [ ] Real-money purchases via a legitimate payment provider with compliance controls

## Phase 9 - Security and optimisation  (partial, ongoing)

- [x] Argon2id password hashing and hashed session tokens
- [x] Input validation, parameterised SQL, body/header limits, timeouts
- [x] CSRF origin check, rate limiting, audit log
- [x] Path traversal protection for static files
- [~] Security documentation and threat model (ARCHITECTURE.md section 4)
- [ ] Anti-cheat for game servers
- [ ] Moderation tools, reporting, chat filtering, account restrictions UI
- [ ] Child safety controls
- [ ] Load testing and performance tuning
- [ ] Third-party security review

## Phase 10 - Launch  (0%)

- [ ] Production deployment (Linux, TLS reverse proxy, process supervision)
- [ ] Monitoring, alerting, backups/restore drills
- [ ] Complete documentation and final QA
- [ ] Public release
