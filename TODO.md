# v0blox TODO

Prioritised. Top item is the next task. `[!]` = blocked in the current environment.

## P0 - Next tasks

1. [ ] **Smoke-test the Windows executables on a real Windows machine**
   - Run `v0blox_server.exe` (check console log, `data\v0blox.db` created),
     then `v0blox_client.exe`: create account, sign in, edit profile, save,
     sign out, sign in with a wrong and a right password, restart the client
     and sign in again, and stop the server with Ctrl+C.
   - Check the GUI visually (layout, fonts, error wrapping) and the Argon2 timing.
   - Try a native build (MSVC or MSYS2 MinGW) with the commands in README.md.
2. [ ] **Finish Phase 2 account features**
   - `POST /api/v1/auth/password` (change password: verify current, rehash,
     revoke other sessions) + `DELETE /api/v1/auth/sessions` (revoke all).
   - Background session cleanup timer instead of cleanup only at startup/login.
   - Tests for both endpoints and session invalidation rules.
   - Client: change-password screen/panel in the dashboard account section.
3. [ ] **TLS for the client** (ADR-012): Schannel or vendored OpenSSL/mbedTLS;
   reject plain `http://` for non-local servers once TLS exists.
4. [ ] **PostgreSQL adapter** `[!] needs a Postgres server/container`
   - `V0_DATABASE_URL` config, libpq or pqxx implementation, PostgreSQL
     migrations, run the test suite against both engines in CI.
5. [ ] **Verify Dockerfile and CI workflow** `[!] needs Docker / GitHub runner`
6. [ ] **Redis-backed rate limiter and session cache** `[!] needs Redis`

## P1 - Phase 2 remainder

- [ ] Account recovery (password reset via email) - needs an email provider;
  single-use hashed token, short TTL, rate limited, audit logged.
- [ ] Email verification (same provider).
- [ ] Profile picture upload with image validation and safe storage.
- [ ] Privacy settings (who can see profile, DM policy).
- [ ] Client: public profile viewer screen (the API client method exists).
- [ ] Auth event notifications (new sign-in email).

## P2 - Phase 3 core platform

- [ ] Game catalogue: `games` table (slug, title, description, creator_id,
      status, thumbnail, timestamps), publish/update API, listing with paging
      and search, detail endpoint.
- [ ] Client: Discover / game detail / creator dashboard screens.
- [ ] Seed/sample data script for local development.
- [ ] Pagination and caching headers.
- [ ] Website (separate decision; the server still has optional static hosting).

## P3 - Later phases (see ROADMAP.md)

- [ ] ADR-008 decision: 3D engine technology and how it plugs into the client.
- [ ] 3D engine core: scene graph, renderer, physics, player controller (Phase 4).
- [ ] WebSocket gateway + authoritative game servers + orchestration (Phase 5).
- [ ] Studio editor + sandboxed scripting (Phase 6).
- [ ] Avatars, inventory, friends, chat, groups, notifications (Phase 7).
- [ ] Marketplace, currency ledger, payouts, payment provider (Phase 8).
- [ ] Moderation tools, reporting, chat filter, child-safety controls (Phase 9).
- [ ] Load tests, monitoring, backups, deployment runbook, code signing (Phase 10).

## Security / quality backlog

- [ ] Reverse-proxy deployment guide with TLS termination and `V0_SECURE_COOKIES=true`.
- [ ] Client: move network calls off the UI thread (worker thread + message post).
- [ ] Client: TLS certificate and hostname checks when TLS is added.
- [ ] Brute-force protection beyond fixed windows (progressive delays / captcha).
- [ ] Win32 UI test automation (or at least a manual test checklist).
- [ ] Dependency scan and licence inventory in CI.
- [ ] Fuzz the HTTP request head parser.
- [ ] Backpressure limit for expensive auth requests (bounded queue).
