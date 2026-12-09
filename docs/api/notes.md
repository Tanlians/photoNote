# Note API (Phase 4)

All endpoints use the Phase 1 envelope and request-id contract. Notes are public
in Phase 4; mutations require a Bearer token and ownership.

## Note object

```json
{
  "id": 1,
  "author_user_id": 1,
  "title": "A photo note",
  "content": "hello",
  "view_count": 12,
  "media_ids": [3, 1],
  "created_at": "2026-12-07T12:00:00Z",
  "updated_at": "2026-12-07T12:00:00Z"
}
```

- `media_ids` preserves the order supplied by the author.
- Image URLs/metadata are fetched from the Media API by ID.
- `title`: 1–120 bytes after trimming; `content`: 0–10,000 bytes.
- Up to 9 unique media IDs.
- `view_count` is the persisted counter used by the views ranking. List and
  ranking responses return the stored value; a successful detail read returns
  the incremented value.

## POST /api/v1/notes

Requires authentication.

```json
{"title":"A photo note","content":"hello","media_ids":[3,1]}
```

Media must exist, be active, and belong to the caller. The note and its media
associations are created in one MySQL transaction.

Success: `201` with the note object. Errors: `400`, `401`, `403` (media not
owned), `503`.

## GET /api/v1/notes

Public latest list.

Query:

- `limit`: 1–50, default 20.
- `cursor`: opaque value returned by the previous page.

Response:

```json
{
  "code": 0,
  "message": "ok",
  "data": {
    "items": [ ... ],
    "next_cursor": "1796032800:42"
  },
  "request_id": "..."
}
```

`next_cursor` is null/absent on the last page. Pagination is keyset-based on
`(created_at, id)`; do not use offsets.

## GET /api/v1/notes/{note_id}

Public. `200` with the note object; `400` invalid id; `404` missing.

After a successful lookup, the application calls
`UPDATE notes SET view_count = view_count + 1 WHERE id = ?`. Counting is
best-effort: a failed counter write is ignored and must not turn a readable note
into an error. There is no per-user deduplication in this phase, so every
successful detail request increments the counter.

## GET /api/v1/rankings

Public read model for the home ranking panel and the full `/rankings` page.
Query:

- `sort`: `likes` (default) or `views`.
- `limit`: 1–50, default 10.
- `cursor`: opaque `next_cursor` from the previous page. Omit for the first page.

`likes` orders by the aggregate like count; `views` orders by
`notes.view_count`. Ties are broken by `created_at DESC, id DESC`. Pagination is
keyset-based on `(score, created_at, id)`, not `OFFSET`; keep passing the same
`sort` when following a cursor.

A cursor is `<likes|views>:<score>:<unix_seconds>:<id>`. It is opaque to
clients; do not construct it manually. A cursor with a different sort returns
`400`.

Example first page:

```json
{
  "code": 0,
  "message": "ok",
  "data": {
    "sort": "likes",
    "items": [
      {
        "id": 12,
        "author_user_id": 3,
        "title": "A photo note",
        "content": "hello",
        "view_count": 42,
        "media_ids": [7],
        "created_at": "2026-12-07T12:00:00Z",
        "updated_at": "2026-12-07T12:00:00Z",
        "like_count": 9,
        "comment_count": 2
      }
    ],
    "next_cursor": "likes:9:1796635200:12"
  },
  "request_id": "..."
}
```

`next_cursor` is `null` on the last page. The home panel requests the top six;
the full ranking page requests 20 at a time and follows cursors until null.

Errors: `400` for an invalid `sort`, `limit`, or cursor, `503` on storage
failure. Ranking reads execute one notes query plus at most one batched
`note_media` query; they do not issue per-note queries.

## PATCH /api/v1/notes/{note_id}

Requires authentication and ownership. At least one of `title`, `content`,
`media_ids` must be present. Omitting `media_ids` keeps the current media set;
providing it replaces the associations. Media validation is the same as create.

Success: `200` with the updated note. Errors: `400`, `401`, `403`, `404`.

## DELETE /api/v1/notes/{note_id}

Requires authentication and ownership. Deletes the note and its `note_media`
rows; media objects are retained. Success: `200` with `data:{}`.

## GET /api/v1/users/{user_id}/notes

Public user note list. Same `limit`/`cursor` semantics as `/notes`.

## Media deletion interaction

`DELETE /api/v1/images/{media_id}` returns `409` while any note references the
media. Delete the note first, then the media owner may delete the media.

## Phase 8 boundary

- No private/visibility rules, drafts, or note revision history.
- Ranking is a read-time aggregate over MySQL with keyset pagination; there is
  no materialized ranking table or cache. Add one only when profiling shows the
  aggregate scan is the bottleneck.
- Ranking pagination can shift when likes/views change between pages, because
  the score is mutable. It never duplicates rows within a stable dataset; an
  OFFSET-based total or snapshot is intentionally not provided.
- View counting is intentionally simple (one increment per detail request). It
  has no bot filtering, per-user deduplication, or Redis counter buffer yet.
- No media binary transfer through bRPC; the web client renders images from
  `/uploads/*` and the lightbox downloads the same static URL as a blob.
