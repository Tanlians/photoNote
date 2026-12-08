# ADR 0007: Login rate limiting

- Status: Accepted (2026-12-07)
- Context: Phase 2 deferred login throttling until `ICache` gained an atomic
  increment operation. Phase 7 adds it without moving business rules into HTTP
  handlers.
- Scope: login only. Registration, password reset and general API throttling
  are separate concerns.

## Decisions

1. **Counter primitive**: `ICache::Increment(key, ttl)` is atomic. The Redis
   adapter uses one Lua script (`INCR` + `EXPIRE` on first increment), so a
   process crash cannot leave a rate-limit key without an expiry.
2. **Application rule**: `LoginUser` depends on the `ILoginRateLimiter` port
   from Identity. The Redis adapter lives in
   `identity/infrastructure/cache_login_rate_limiter.*`; HTTP handlers only pass
   the client IP.
3. **Key**: SHA-256 of normalized username + `\n` + client IP, stored under a
   fixed `identity:login:` logical prefix. Hashing bounds key length and avoids
   storing plain usernames/IPs in Redis keys.
4. **Policy**: default 5 attempts per 15 minutes (`login.max_attempts`,
   `login.window_seconds`). The counter is consumed before password
   verification, so blocked requests do not pay PBKDF2 cost. Blocked attempts
   return `kRateLimited` / 429 with the generic message "too many login
   attempts".
5. **Reset**: a successful password verification clears the counter. A reset
   failure is ignored because credentials are already valid and the counter
   expires naturally.
6. **Failure mode**: limiter storage failures make login fail closed with
   `kUnavailable` / 503. Redis is already part of the readiness probe; allowing
   an outage to bypass brute-force protection is not acceptable.
7. **Invalid usernames**: invalid input uses a shared `invalid` marker in the
   key so malformed username attempts still consume the IP's bucket.

## Consequences

- Simple fixed-window limiting with no distributed lock or in-process state.
- NAT users share an IP bucket; the username component limits cross-account
  spraying from the same address. Distributed attacks and IPv6 rotation remain
  out of scope and should be handled by Nginx/WAF or a future risk engine.
- Redis outages block login until the cache recovers; this is intentional and
  visible through `/readyz`.
- The limit is configurable per deployment and covered by unit, Redis
  integration and HTTP smoke tests.
