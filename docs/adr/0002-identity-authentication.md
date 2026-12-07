# ADR 0002: Identity authentication baseline

- Status: Accepted (2026-12-07)
- Context: Phase 2 adds registration, login, logout, current user and profile
  editing. The Phase 2 plan review found that Phase 1 has no HTTP request body,
  no JSON reader, no auth route metadata and no password-hash execution policy.
- Scope: these decisions cover Phase 2 only. They do not change Phase 1
  infrastructure contracts except where explicitly listed.

## Decisions

1. **Login identifier**: Phase 2 identifies users by `username` only.
   Usernames are normalized to lowercase and restricted to 3–32 characters
   `[a-z0-9_]`. Email/phone login is deferred. `display_name` is a separate
   human-facing field.
2. **Password hashing**: use PBKDF2-HMAC-SHA256 through OpenSSL
   (`PKCS5_PBKDF2_HMAC`), 120,000 iterations by default, a 16-byte random salt
   and a 32-byte derived key. The stored format is self-describing:
   `pbkdf2-sha256$<iterations>$<base64url(salt)>$<base64url(hash)>`.
   Verification rejects malformed or unsupported hashes and uses a
   constant-time comparison. Iteration counts are configuration, not request
   data.
3. **Hash execution**: password hashing is CPU-bound and must not occupy a bthread
   worker for the full hash duration. Phase 2 implements a dedicated, bounded
   CPU executor and waits from the request bthread with a bthread-aware wait.
   Queue-full or executor-shutdown results in `kResourceExhausted`/503. The
   implementation must not wait on a `std::condition_variable` on a bthread.
4. **Tokens**: issue 32 random bytes encoded as base64url (43 characters).
   The plaintext token is returned once. Only its SHA-256 lowercase hex digest
   is stored in MySQL. Tokens travel in `Authorization: Bearer <token>`.
5. **Sessions**: one session row per successful login; multiple active sessions
   per user are allowed. Fixed lifetime of 7 days by default. Logout revokes the
   current session. Expired/revoked sessions are rejected; expired rows may be
   cleaned lazily or by a later maintenance job.
6. **Rate limiting**: login rate limiting is deferred to Phase 7. The Phase 1
   `ICache` port has no atomic increment/expiry operation and cannot implement a
   correct limiter. Phase 2 therefore does not promise 429. If rate limiting is
   added earlier, the cache port/adapter must first gain an atomic operation.
7. **API shape**: use the paths already fixed in `CLAUDE_CODE_PLAN.md` under
   `/api/v1`: `/user/register`, `/user/login`, `/user/logout`, `/user/me`,
   `/users/{user_id}`, `/user/profile`. Registration does not auto-login; the
   client calls login to obtain a token.
8. **Configuration**: identity settings live in a separate
   `config/identity.conf` loaded by the composition root. The platform config
   loader remains responsible for platform/app settings; Identity must not add
   business fields to `AppConfig`.
9. **Timestamps**: persist UTC timestamps; serialize API timestamps as
   `YYYY-MM-DDTHH:MM:SSZ`.

## Consequences

- Positive: Phase 2 has explicit authentication semantics and no dependency on
  a future cache primitive.
- Negative: login rate limiting and email/phone login are deferred. PBKDF2 is a
  CPU cost; the executor must be sized and monitored.
- Follow-ups: add atomic cache operations and a login limiter in Phase 7;
  consider a password-hash upgrade path when the algorithm parameters change.
