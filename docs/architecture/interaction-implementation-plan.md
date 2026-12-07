# Interaction Phase 5 implementation plan

> Status: implemented and verified (2026-12-07). Same module split as
> Identity/Media/Note.
>
> Delivered: comment/like domain and application use cases, MySQL repositories,
> Note lookup adapter, HTTP handlers, migrations 0007/0008, unit + MySQL
> integration tests, and `scripts/smoke_interaction.sh`.
>
> Deferred: favorites, comment cursor pagination, replies, moderation,
> notifications and Redis like-count cache.

## Files

```text
backend/modules/interaction/
├── domain/comment.*
├── ports/comment_repository.h, like_repository.h, note_lookup.h
├── application/add_comment.*, list_comments.*, delete_comment.*,
│              like_note.*, unlike_note.*, get_interaction_summary.*,
│              get_like_state.*
├── infrastructure/mysql_comment_repository.*, mysql_like_repository.*,
│                   note_lookup_adapter.*, mysql_mapping.*
└── delivery/http/comment_dto.*, interaction_handlers.*

backend/modules/note/application/get_note_reference.*
migrations/0007_comments.up.sql
migrations/0008_note_likes.up.sql
```

## Acceptance

- Comments created/list/deleted with note existence and authorship checks.
- Likes idempotent; duplicate likes produce one row; counts correct.
- Public summary (`GET .../interactions`) and authenticated caller like state
  (`GET .../like`) are served by application use cases, not handlers.
- Note deletion cascades comments/likes.
- Interaction does not access Note repositories directly.
- Unit, MySQL integration and HTTP smoke tests pass without regressing prior
  phases.
