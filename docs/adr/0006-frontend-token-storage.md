# ADR 0006: Frontend token storage

- Status: Accepted (2026-12-07)
- Context: Phase 6 adds a Vue 3 web client. The Phase 2 Identity API issues
  opaque Bearer tokens and accepts them only in the `Authorization` header.
- Scope: Phase 6 frontend. Server-side cookie authentication is deferred.

## Options considered

1. **`localStorage` Bearer token** — survives tab close and is shared between
   tabs, but a single XSS bug exposes a long-lived credential with no tab
   boundary.
2. **`sessionStorage` Bearer token** — cleared when the tab closes and not
   shared with other tabs, so a stolen token has a smaller persistence window.
   Still readable by injected scripts.
3. **In-memory only** — safest against persistence, but every page reload logs
   the user out, which is unacceptable for a normal browsing experience without
   a refresh mechanism.
4. **HttpOnly cookie session** — scripts cannot read the token, but requires
   server-side cookie issuance/parsing, CSRF protection for state-changing
   requests, and a different auth contract. It is the preferred long-term
   direction but is a backend change beyond Phase 6.

## Decision

Phase 6 stores the Bearer token in `sessionStorage` under `imagenote.token`
(`frontend/src/api/token.ts`) and sends it through `Authorization: Bearer`.
`localStorage` is deliberately not used.

XSS risk is reduced, not eliminated:

- Vue templates auto-escape interpolations; the app does not use `v-html` and
  renders note/comment text as plain text.
- No third-party scripts are loaded by the app.
- Tokens and passwords are never logged by the client or the server.
- A strict CSP with no inline script is recommended at the Nginx boundary
  before any public deployment.

## Consequences

- Reloading the tab keeps the session; closing it requires logging in again.
- Multiple tabs do not share a session in Phase 6.
- Password changes and token revocation are not yet exposed in the UI; logout
  calls `POST /api/v1/user/logout` and always clears local state.
- If XSS is introduced, a token can be exfiltrated. Phase 7 should evaluate
  HttpOnly cookie sessions with CSRF protection, then remove the token from
  response bodies and client storage.
