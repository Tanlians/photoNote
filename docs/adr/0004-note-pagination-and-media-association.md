# ADR 0004: Note pagination, media association and deletion

- Status: Accepted (2026-12-07)
- Context: Phase 4 adds image notes and lists. Notes reference Media IDs; lists
  must use stable cursor pagination; Note/Media are separate modules.
- Scope: Phase 4 only.

## Decisions

1. **Note API**: `/api/v1/notes` is the canonical path:
   - `POST /notes` (Bearer, author)
   - `GET /notes` (public latest list)
   - `GET /notes/{note_id}` (public)
   - `PATCH /notes/{note_id}` (Bearer, author)
   - `DELETE /notes/{note_id}` (Bearer, author)
   - `GET /users/{user_id}/notes` (public user list)
2. **Pagination**: stable descending cursor on `(created_at, id)`. API takes
   `limit` (default 20, max 50) and an opaque cursor of the form
   `"<unix_seconds>:<id>"`. SQL uses a keyset predicate, never `OFFSET`.
3. **Media association**: `note_media(note_id, media_id, sort_order)`.
   `sort_order` preserves the client-provided order; media IDs are unique per
   note and limited to 9. The Note module verifies each Media is active and
   owned by the author through a Media application query port.
4. **Transactions**: create/update note and note_media in one MySQL transaction.
   `note_media` has a note cascade and a media restrict foreign key.
5. **Delete note**: hard-delete the note; `note_media` rows cascade. Media
   binaries/metadata are not deleted by note deletion; the owner may delete an
   unreferenced media later.
6. **Delete media**: Media checks `note_media` before changing state or deleting
   the object. A referenced media returns `kConflict`/409. The Media module does
   not query Note tables directly; a Note infrastructure adapter implements the
   Media reference-checker port.
7. **Visibility**: Phase 4 notes are public by default; private notes are a
   later feature. Ownership is required for mutation.
8. **JSON**: note responses include ordered `media_ids`; clients fetch image
   metadata/URLs through the Media API. No binary through bRPC.

## Consequences

- Stable pagination without offset drift.
- Deleting a note does not unexpectedly delete shared media.
- Media delete is blocked while referenced; orphan media remain possible if the
  owner never deletes them.
- Note list still needs media-ID lookups; indexed and bounded to `limit`.
- Private notes/visibility and feed ranking are deferred.
