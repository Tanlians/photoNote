# ADR 0013: Note view ranking and image lightbox

- Status: Accepted (2026-12-08)
- Context: ImageNote's primary purpose is publishing and viewing images. The
  home page exposed only the latest-note feed, and image detail pages only showed
  a static grid with per-image download. Users asked for like/view rankings and
  a richer image-viewing experience.
- Scope: the Note read model, one migration, HTTP delivery, and frontend image
  browsing. No new service, broker, cache dependency, or image transfer through
  bRPC.

## Decisions

1. Persist the view counter on `notes.view_count` (`BIGINT UNSIGNED`, default 0)
   in `0010_note_view_count.up.sql`, with
   `idx_notes_view_count (view_count, created_at, id)`.
2. Increment the counter in the Note detail application use case with one atomic
   prepared `UPDATE notes SET view_count = view_count + 1 WHERE id = ?`. The
   write is best-effort: failures are ignored so a readable note does not become
   an error. The returned note includes the incremented value.
3. Add `GET /api/v1/rankings?sort=likes|views&limit=1..50&cursor=...`. The Note
   repository computes aggregate like/comment counts, orders by the requested
   metric with `(created_at, id)` tie-breakers, and batch-loads media IDs.
   Defaults: `sort=likes`, `limit=10`.
4. Paginate rankings with an opaque keyset cursor containing the sort, score,
   `created_at` and id (`likes:<score>:<seconds>:<id>` or the views equivalent).
   The repository fetches `limit + 1` rows to decide `next_cursor`; no `OFFSET`
   or total-count query is used. There is still no ranking table or Redis
   counter. If profiling shows the aggregate scan is the bottleneck, the next
   step is a documented summary read model, not extra SQL in HTTP handlers.
5. Extend the Vue home page with a top-six ranking panel and likes/views tabs.
   Reuse existing note cards, media store caching, and `/uploads/*` URLs.
6. Add a keyboard-accessible image lightbox: click to open, previous/next
   wrapping, `Escape` to close, arrow keys to navigate, body scroll lock while
   open, and original-image download. Images remain unpixelated; only UI chrome
   follows the pixel theme.
7. Add a full `/rankings` page with likes/views tabs, large image-and-text
   ranking entries, and cursor-backed “加载更多”. The home panel links into the
   page with the active sort. The page preserves its sort, scroll and loaded page
   count in `sessionStorage` when opening a note and returning.
8. Preserve the home entry point across note navigation. The views tab is
   represented as `?rank=views`, the App RouterView is keyed by `route.path` so a
   query-only tab change does not remount the page, and the ranking tab, loaded
   page count and `window.scrollY` are saved in `sessionStorage`. On return,
   HomeView reloads up to 10 feed pages, waits for the ranking/data DOM, then
   restores the scroll position. This covers both browser back and the explicit
   “返回发现” link.

## Alternatives considered

- **Redis view counter**: would be rebuildable and fast, but adds a second
  source of truth and reconciliation work before there is evidence the MySQL
  counter is a bottleneck. Rejected for this phase.
- **Materialized ranking table**: avoids ordering by aggregate at read time, but
  requires refresh scheduling and consistency semantics. Rejected until load
  tests justify it.
- **Per-user view deduplication**: needs an additional `note_views` table and a
  definition of a view window. Rejected for now; the API documents one increment
  per successful detail request.
- **Serving image bytes through bRPC**: violates the architecture rule. Nginx
  and static storage remain the only image path.

## Consequences

- Positive: ranking and lightbox are implemented with existing MySQL and Vue
  primitives; no new runtime dependency. Ranking media loading remains batched,
  preserving the N+1 fix.
- Negative: ranking likes requires an aggregate scan over `note_likes` and
  `comments`; view counts are inflated by refreshes and automated clients until
  deduplication is added. The existing `(created_at, id)` index does not fully
  cover likes ranking.
- Follow-ups: benchmark ranking queries with a larger dataset; consider summary
  counters, an abuse-resistant view window, and a stable snapshot/total only if
  users need page jumps. Cursor pagination already covers the full list.
