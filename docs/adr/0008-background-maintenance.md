# ADR 0008: Background maintenance and cleanup

- Status: Accepted (2026-12-07)
- Context: expired sessions and unreferenced image objects accumulate over time.
  Phase 7 needs bounded cleanup without adding a broker, external scheduler or a
  second service.
- Scope: session expiry cleanup and orphan media cleanup in the single bRPC
  process. Backups and monitoring are separate operational concerns.

## Decisions

1. **Scheduler**: `MaintenanceService` owns one dedicated `std::thread`, not a
   bthread worker. It runs once immediately after the HTTP server starts, then
   every `maintenance.interval_seconds`. `0` disables it. Shutdown is
   condition-variable driven and joins before MySQL/storage are destroyed.
2. **Bounded work**: each media pass scans at most `maintenance.batch_size`
   active orphans and at most the same number of retry rows. No unbounded loop
   or queue is introduced.
3. **Sessions**: `CleanupExpiredSessions` deletes rows with
   `expires_at <= now` and returns the affected row count.
4. **Orphan media**: a row is eligible only when it is active, older than
   `maintenance.orphan_media_age_seconds` (default 24h), and has no
   `note_media` row. `MarkDeletingIfUnreferenced` atomically re-checks those
   conditions in the `UPDATE`; a concurrent reference makes the claim fail.
5. **Deletion order**: claim the row, delete the storage object, then delete
   the row. If either storage or metadata deletion fails, the row remains in
   `deleting` state and is retried after `min(orphan_age, 1h)`. Storage delete
   is idempotent for missing files.
6. **Safety**: cleanup never touches an active media row younger than the
   orphan age. The grace period protects a user composing a note with uploaded
   images. Cleanup never bypasses the `note_media` reference check.
7. **Observability**: each pass logs `maintenance_sessions` and
   `maintenance_media` with deleted/scanned/failed counters, or a structured
   warning on failure. No request data or secrets are logged.
8. **Configuration**:
   - `maintenance.interval_seconds` (0 disables; otherwise 60–86400)
   - `maintenance.orphan_media_age_seconds` (60–2592000)
   - `maintenance.batch_size` (1–1000)

## Consequences

- Cleanup is eventually consistent and safe to retry; a failed storage delete
  leaves a `deleting` row rather than an active broken object.
- The schedule is single-process only. Multiple application instances must not
  each run unbounded cleanup; the batch claim prevents duplicate deletes, but a
  future shared scheduler may be preferable at larger scale.
- A note creation that validated media just before a concurrent claim can still
  reference a `deleting` row during a very small race window. The reference
  check prevents the common case; stronger locking would require changing the
  note/media transaction contract and is deferred.
- Deleting a note leaves its media to this cleanup job after the grace period;
  no request path blocks on filesystem deletion.
