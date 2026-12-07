# Media Phase 3 implementation plan/status

> Status: Phase 3 vertical slice implemented and smoke-tested (2026-12-07).
> See ADR 0003, `docs/api/media.md`, and `docs/database/media-schema.md`.

## Implemented

- `backend/modules/media/domain/`:
  - image magic-byte detection for JPEG/PNG/GIF/WebP
  - MIME and filename-extension consistency checks
  - `MediaObject`/`MediaStatus`/`MediaView`
- `backend/modules/media/ports/`:
  - synchronous `IMediaStorage` for application code
  - `IMediaRepository`
- `backend/modules/media/application/`:
  - `UploadImage`: validation, key generation, storage write, metadata insert,
    compensation on metadata failure
  - `GetImage`: public metadata/URL
  - `DeleteImage`: owner check, `deleting` transition, storage delete, metadata
    delete
- `backend/modules/media/infrastructure/`:
  - `LocalMediaStorage` bridge to async `IObjectStorage` via
    `PutObjectAndWait`/`DeleteObjectAndWait`
  - MySQL `media_objects` repository
- `backend/delivery/http/multipart.*`: bounded multipart/form-data parser
- `backend/modules/media/delivery/http/`: upload/GET/delete handlers
- Delivery `Content-Type` bridge fix: brpc stores Content-Type separately from
  `HeaderBegin()/HeaderEnd()`
- `migrations/0004_media_objects.up.sql`
- App routes:
  - `POST /api/v1/images/upload` (Bearer)
  - `GET /api/v1/images/{media_id}` (public metadata)
  - `DELETE /api/v1/images/{media_id}` (Bearer, owner)
- `deploy/nginx/imagenote.conf.example` for `/uploads/*`
- Tests:
  - multipart parser, image format, media application, MySQL repository
  - `scripts/smoke_media.sh` upload/GET/fake-image/delete/log-redaction

## Design boundaries

- Image binaries never flow through bRPC; Nginx serves `/uploads/*`.
- MySQL metadata is authoritative; URL is derived.
- Filesystem and MySQL are not transactional; upload compensates, delete uses
  `deleting` state.
- Client filenames are never used as paths; storage keys are generated.
- Server body limit must exceed the image limit plus multipart overhead
  (example uses 12 MiB; image limit is 10 MiB).

## Not in Phase 3

- Thumbnails/transforms, EXIF stripping, image decoding/scanning
- S3 adapter
- Upload rate limiting (later hardening)
- Orphan/deleting cleanup job
- Note reference checks (arrive with Phase 4 Note)
- Production Nginx/TLS/backup configuration
