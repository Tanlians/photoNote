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
  "media_ids": [3, 1],
  "created_at": "2026-12-07T12:00:00Z",
  "updated_at": "2026-12-07T12:00:00Z"
}
```

- `media_ids` preserves the order supplied by the author.
- Image URLs/metadata are fetched from the Media API by ID.
- `title`: 1–120 bytes after trimming; `content`: 0–10,000 bytes.
- Up to 9 unique media IDs.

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

## Phase 4 boundary

- No private/visibility rules, drafts, comments, likes or feed ranking.
- No media binary transfer through bRPC.
- No note revision history.
