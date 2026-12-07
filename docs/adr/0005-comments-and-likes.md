# ADR 0005: Comments and likes

- Status: Accepted (2026-12-07)
- Context: Phase 5 adds comments and note likes. Comments/likes are
  relationships in MySQL; the Note module must remain independent.
- Scope: Phase 5; favorites and comment pagination are later.

## Decisions

1. **Comment API**:
   - `GET /api/v1/notes/{note_id}/comments?limit=50` (public)
   - `POST /api/v1/notes/{note_id}/comments` (Bearer)
   - `DELETE /api/v1/comments/{comment_id}` (Bearer, author)
2. **Comment ordering**: oldest-first by `(created_at, id)`, bounded `limit`
   (1–100, default 50). Phase 5 does not add comment cursor pagination.
3. **Like API**:
   - `PUT /api/v1/notes/{note_id}/like` (Bearer)
   - `DELETE /api/v1/notes/{note_id}/like` (Bearer)
   - Both are idempotent and return `{liked, like_count}`.
4. **MySQL source of truth**: `comments` and `note_likes` rows are authoritative.
   `note_likes` has `PRIMARY KEY(user_id, note_id)`. Redis like counts are not
   used in Phase 5; if added later they are rebuildable caches.
5. **Note existence**: Interaction queries Note through a public
   `GetNoteReference` application query via an adapter; it does not access Note
   repositories directly.
6. **Ownership**: only the comment author can delete a comment. Likes can be
   added/removed only by the authenticated user; no note-author role checks are
   needed for likes.
7. **Deletion**: deleting a note cascades its comments and likes (FK cascade).
   Deleting a comment is hard delete.
8. **Limits**: comment content 1–1,000 bytes, trims surrounding whitespace.
   No HTML sanitization is performed server-side; clients must treat comment
   text as plain text. Phase 5 stores text only.

## Consequences

- Simple, idempotent interactions without distributed counters.
- Comment list is bounded but not cursor-paginated in Phase 5.
- Like counts are a COUNT query; acceptable at the phase scale, cache later.
- No moderation, replies, comment likes, favorites or notification side effects.
