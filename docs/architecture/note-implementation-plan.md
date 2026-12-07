# Note Phase 4 implementation plan

> Status: implemented and verified (2026-12-07). Uses the same
> domain/ports/application/infrastructure/delivery split as Identity and Media.
>
> Delivered: Note domain/cursor validation, MySQL note repository with
> transactions, cursor lists, media ownership lookup, Note-to-Media reference
> checker, HTTP DTO/handlers, migrations 0005/0006, unit + MySQL integration
> tests, and `scripts/smoke_note.sh`.
>
> Deferred: private visibility, drafts, note revisions, feed ranking.

## Files

```text
backend/modules/note/
├── domain/note.*, note_cursor.*
├── ports/note_repository.h, media_lookup.h
├── application/create_note.*, update_note.*, delete_note.*,
│              get_note.*, list_notes.*, list_user_notes.*
├── infrastructure/mysql_note_repository.*, mysql_note_media_reference_checker.*,
│                   media_lookup_adapter.*
└── delivery/http/note_dto.*, note_handlers.*

migrations/0005_notes.up.sql
migrations/0006_note_media.up.sql
```

Delivery prerequisites:

- `JsonObject` object/number arrays
- `JsonReader` unsigned-integer arrays
- query-string parser
- Media `IMediaReferenceChecker` + `GetMediaReference` query
- Note infrastructure adapter for Media reference checking and lookup

## Order

1. Contracts/ADR/API/schema.
2. Delivery helpers and Media reference-checker port.
3. Note domain/ports/application with fakes.
4. MySQL repository and reference-checker adapter.
5. HTTP DTO/handlers.
6. App wiring and routes.
7. Migrations, unit/integration tests, note smoke.
8. Docs/runbook update.

## Acceptance

- Create/update/delete ownership enforced.
- Note+media transaction rollback on failure.
- Media referenced by a note cannot be deleted (409).
- List pagination stable with cursor; no OFFSET.
- Note deletion removes note_media but retains media.
- Existing Phase 1/2/3 tests and smoke tests do not regress.
