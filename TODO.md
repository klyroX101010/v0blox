# v0blox TODO

Prioritised. Top item is the next task. `[!]` = blocked in the current
environment.

## P0 - Next tasks

1. [ ] **Finish Phase 2 account features**
   - `POST /api/v1/auth/password` (change password: verify current, rehash,
     revoke other sessions) + `DELETE /api/v1/auth/sessions` (revoke all).
   - Background session cleanup timer instead of cleanup only at startup/login.
   - Tests for both endpoints and session invalidation rules.
   - Web: change-password form in the dashboard account card.
2. [ ] **PostgreSQL adapter** `[!] needs a Postgres server/container`
   - `V0_DATABASE_URL` config, `db::Database` interface split, libpq or pqxx
     implementation, PostgreSQL migrations, run test suite against both engines
     in CI.
3. [ ] **Verify Dockerfile and CI workflow** `[!] needs Docker / GitHub runner`
4. [ ] **Redis-backed rate limiter and session cache** `[!] needs Redis`
5. [ ] **Verify the built web client is served correctly by the server in a
   fresh environment** (done locally on :8080; add to CI smoke test)

## P1 - Phase 2 remainder

- [ ] Account recovery (password reset via email) - needs an email provider
      (e.g. transactional email service); design token flow: single-use hashed
      token, short TTL, rate limited, audit logged.
- [ ] Email verification (same provider).
- [ ] Profile picture upload with image validation and safe storage.
- [ ] Privacy settings (who can see profile, DM policy).
- [ ] Web: public profile page `/u/:username`.
- [ ] Auth event notifications (new sign-in email).

## P2 - Phase 3 core platform

- [ ] Game catalogue: `games` table (slug, title, description, creator_id,
      status, thumbnail, timestamps), publish/update API, listing with paging
      and search, detail endpoint.
- [ ] Web: Discover page, game detail page, creator dashboard page.
- [ ] Seed/sample data script for local development.
- [ ] Pagination and caching headers.

## P3 - Later phases (see ROADMAP.md)

- [ ] ADR-008 decision: 3D engine/game client technology.
- [ ] 3D engine core: scene graph, renderer, physics, player controller (Phase 4).
- [ ] WebSocket gateway + authoritative game servers + orchestration (Phase 5).
- [ ] Studio editor + sandboxed scripting (Phase 6).
- [ ] Avatars, inventory, friends, chat, groups, notifications (Phase 7).
- [ ] Marketplace, currency ledger, payouts, payment provider (Phase 8).
- [ ] Moderation tools, reporting, chat filter, child-safety controls (Phase 9).
- [ ] Load tests, monitoring, backups, deployment runbook (Phase 10).

## Security / quality backlog

- [ ] Reverse-proxy deployment guide with TLS termination and `V0_SECURE_COOKIES=true`.
- [ ] Add `Content-Security-Policy` (needs to match Vite build output).
- [ ] Brute-force protection beyond fixed windows (progressive delays / captcha).
- [ ] Web unit tests (Vitest) and an end-to-end smoke test.
- [ ] Dependency scan and licence inventory in CI.
- [ ] Fuzz the HTTP request head parser.
- [ ] Backpressure limit for expensive auth requests (bounded queue).
