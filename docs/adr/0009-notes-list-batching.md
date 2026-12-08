# ADR 0009: Batch-load note media for list pages

- Status: Accepted (2026-12-07)
- Context: Phase 7 load testing found `503 database unavailable` and p99 around
  1.5 s at 300 QPS. `MySqlNoteRepository::ListWithAuthor` issued one
  `note_media` query per note after the page query, so a 20-note page used 21
  MySQL round trips.
- Scope: note list pages (`/notes`, `/users/{id}/notes`). Note detail remains a
  single-note fetch.

## Decision

1. After loading the page of notes, collect note IDs and fetch all associations
   with one prepared query:
   `SELECT note_id, media_id FROM note_media WHERE note_id IN (?, ...) ORDER BY note_id, sort_order`.
2. Build a map `note_id -> ordered media_ids` and attach it to the page items.
3. Keep `FindById`'s single-note query unchanged.
4. Cap page size through the existing note pagination limit so the `IN` list is
   bounded (at most 100 IDs today).
5. Do not use a database-side `GROUP_CONCAT`; it complicates parsing, length
   limits and ordering. The two-query approach keeps prepared statements and
   portable SQL.

## Consequences

- A 20-note list now uses two queries instead of 21, removing the measured
  connection/timeout pressure.
- Dynamic placeholder count creates a small set of prepared statements (one per
  page size); the 128-statement cache bounds it.
- The repository remains transactional only for writes; list reads are
  eventually consistent with concurrent note updates, which is acceptable for
  the current API.
- Local post-fix measurements: 500 QPS read, 100% success, p95 3 ms, p99 5 ms.
  Production data volume still requires its own benchmark.
