# Interaction API (Phase 5)

All endpoints use the Phase 1 envelope. Comments and likes are public to read;
mutations require a Bearer token.

## Comment object

```json
{
  "id": 1,
  "note_id": 3,
  "author_user_id": 1,
  "content": "nice",
  "created_at": "2026-12-07T12:00:00Z"
}
```

## GET /api/v1/notes/{note_id}/comments

Public. Query `limit` 1–100, default 50. Comments are ordered oldest-first by
`(created_at, id)`. Phase 5 has no cursor for comments.

Success: `200` with `data.items` array. Errors: `400`, `404` note missing.

## POST /api/v1/notes/{note_id}/comments

Requires authentication.

```json
{"content":"nice"}
```

Content is trimmed, 1–1000 bytes. Success: `201` with the comment object.
Errors: `400`, `401`, `404`.

## DELETE /api/v1/comments/{comment_id}

Requires authentication and comment authorship. Hard delete. Success: `200`
with `data:{}`. Errors: `401`, `403`, `404`.

## GET /api/v1/notes/{note_id}/interactions

Public. Returns aggregate counters without exposing who liked the note. This is
the endpoint the web client uses for the public like/comment totals.

Success: `200`

```json
{"like_count":12,"comment_count":3}
```

Errors: `400`, `404` note missing.

## GET /api/v1/notes/{note_id}/like

Requires authentication. Returns the caller's current like state together with
the total like count, so the client can render the initial button state without
guessing.

Success: `200` with `{"liked":true,"like_count":12}`. Errors: `401`, `404`.

## PUT /api/v1/notes/{note_id}/like

Requires authentication. Idempotent: liking twice keeps one row.

Success: `200`

```json
{"liked":true,"like_count":12}
```

Errors: `401`, `404`.

## DELETE /api/v1/notes/{note_id}/like

Requires authentication. Idempotent: removing a non-existent like is successful.

Success: `200` with `{"liked":false,"like_count":N}`. Errors: `401`, `404`.

## Phase 5 boundary

- No replies, comment likes, comment pagination/cursor, moderation or
  notifications.
- No favorites yet.
- Like counts are MySQL COUNT queries; no Redis counter cache yet.
- Comment text is stored as plain text; server does not render HTML.
