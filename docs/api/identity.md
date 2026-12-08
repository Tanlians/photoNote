# Identity API (Phase 2)

All endpoints use the Phase 1 envelope and request-id contract described in
[error-contract.md](error-contract.md).

- Prefix: `/api/v1`
- Request/response bodies: `application/json; charset=utf-8`
- Authentication: `Authorization: Bearer <token>`
- Timestamps: UTC ISO 8601, `YYYY-MM-DDTHH:MM:SSZ`
- `request_id` is echoed in the envelope and `X-Request-ID`.

## User object

`data.user`:

```json
{
  "id": 1,
  "username": "alice",
  "display_name": "Alice",
  "bio": "",
  "created_at": "2026-12-07T12:00:00Z"
}
```

Password hashes, token hashes and internal status are never returned.

## POST /api/v1/user/register

Public. Does not create a session.

Request:

```json
{
  "username": "alice",
  "password": "secret123",
  "display_name": "Alice"
}
```

Validation:

- `username`: 3–32 characters, lowercase letters/digits/underscore after
  normalization (input is lowercased).
- `password`: 8–128 bytes.
- `display_name`: 1–64 characters, not only whitespace.

Success: `201`

```json
{"code":0,"message":"ok","data":{"user":{...}},"request_id":"..."}
```

Errors: `400` validation, `409` username already exists, `503` database
unavailable.

## POST /api/v1/user/login

Public.

Request:

```json
{"username":"alice","password":"secret123"}
```

Success: `200`

```json
{
  "code": 0,
  "message": "ok",
  "data": {
    "token": "opaque-token",
    "expires_at": "2026-12-14T12:00:00Z",
    "user": {...}
  },
  "request_id": "..."
}
```

Errors: `400` malformed request, `401` invalid credentials, `503` database or
token-generation unavailable. Invalid credentials use one generic message and do
not reveal whether the username exists.

## POST /api/v1/user/logout

Requires authentication. Revokes the session represented by the bearer token.

Success: `200`

```json
{"code":0,"message":"ok","data":{},"request_id":"..."}
```

Errors: `401` missing/invalid/expired token. Logout is idempotent from the
client’s perspective: a token that is already revoked is rejected as
unauthenticated.

## GET /api/v1/user/me

Requires authentication.

Success: `200`

```json
{"code":0,"message":"ok","data":{"user":{...}},"request_id":"..."}
```

## GET /api/v1/users/{user_id}

Public profile.

Success: `200` with the user object. Errors: `400` invalid id, `404` user not
found.

## PATCH /api/v1/user/profile

Requires authentication. At least one of `display_name` or `bio` must be
present; omitted fields keep their current values.

Request:

```json
{"display_name":"Alice Chen","bio":"hello"}
```

Validation:

- `display_name`: 1–64 characters, not only whitespace.
- `bio`: 0–500 characters.

Success: `200` with the updated user object. Errors: `400`, `401`, `404`.

## Error codes

| Situation | ErrorCode | HTTP |
|---|---|---:|
| Malformed JSON, missing/wrong fields, invalid path id | `kInvalidArgument` | 400 |
| Missing/invalid/expired/revoked token, wrong password | `kUnauthenticated` | 401 |
| Username already exists | `kConflict` | 409 |
| User not found | `kNotFound` | 404 |
| Database/token/hash executor unavailable | `kUnavailable` / `kResourceExhausted` | 503 |
| Too many login attempts | `kRateLimited` | 429 |
| Unexpected internal failure | `kInternal` | 500 |

Login attempts are counted per normalized username + client IP. The default
limit is 5 attempts per 15 minutes; a successful login resets the counter.
Blocked attempts fail with `429` before password verification. Redis is
required: if the limiter cannot reach Redis, login fails closed with `503`.
See `docs/adr/0007-login-rate-limiting.md`.

## Notes

- Registration and login are separate; a client must call login to get a token.
- Access tokens are opaque; clients must not parse or assume their structure.
- Request/response bodies must not contain tokens in query strings; logs never
  include request bodies or authorization headers.
