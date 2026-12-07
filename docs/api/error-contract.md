# HTTP error contract (Phase 1)

Phase 1 exposes only operational endpoints, but the envelope and request-id
behavior are the contract future `/api/v1` handlers must reuse.

## Success

```json
{"code":0,"message":"ok","data":{"status":"ok","version":"0.1.0"},"request_id":"..."}
```

- `code`: 0 for success.
- `message`: stable, safe for clients.
- `data`: JSON object (or null only for errors).
- `request_id`: 32 lowercase hex or a validated inbound id.

## Error

```json
{"code":1004,"message":"not found","data":null,"request_id":"..."}
```

- `Error.detail` (SQL text, exception text, stack details) is internal and must
  never be serialized.
- No SQL errors, credentials, stack traces or probe error messages are returned.

## Codes and HTTP statuses

| ErrorCode | Value | HTTP |
|---|---:|---:|
| `kInvalidArgument` | 1001 | 400 |
| `kUnauthenticated` | 1002 | 401 |
| `kPermissionDenied` | 1003 | 403 |
| `kNotFound` | 1004 | 404 |
| `kConflict` | 1005 | 409 |
| `kRateLimited` | 1006 | 429 |
| `kResourceExhausted` | 1007 | 503 |
| `kUnavailable` | 1008 | 503 |
| `kInternal` | 1009 | 500 |
| unknown | — | 500 |

`405 Method Not Allowed` is returned directly by the gateway with code 1001
and an `Allow` header listing allowed methods.

## Request id

- Inbound header: `X-Request-ID`.
- Valid: 1–64 characters from `[A-Za-z0-9._-]`; reused.
- Missing/invalid: server generates 16 random bytes -> 32 lowercase hex.
- Echoed in the response body and `X-Request-ID` response header.
- Logged as a structured field; query strings and bodies are not logged.

## Common headers

- `Content-Type: application/json; charset=utf-8`
- `Cache-Control: no-store`
- `X-Content-Type-Options: nosniff`
- `X-Request-ID`

## Phase 1 endpoints

- `GET /healthz` -> 200 liveness, version.
- `GET /readyz` -> 200 when MySQL/Redis probes pass, else 503 with
  `{"status":"degraded","checks":{"mysql":"unavailable","redis":"..."}}`.
- Anything else -> 404 JSON.
- brpc built-in `/status`/`/vars` are available only on `internal_port`, not the
  main port (the master service handles main-port requests).

Phase 2 Identity endpoints are documented in [identity.md](identity.md).
Phase 3 Media endpoints are documented in [media.md](media.md).
Phase 4 Note endpoints are documented in [notes.md](notes.md).
Phase 5 Interaction endpoints are documented in [interactions.md](interactions.md).
