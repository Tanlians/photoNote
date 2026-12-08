# Media API (Phase 3)

All endpoints use the Phase 1 envelope and request-id contract. Authentication
uses `Authorization: Bearer <token>`.

Binary image files are **not** served by bRPC. The API returns a URL served by
the local Vite `/uploads` middleware in development, and by Nginx or object
storage in production, from the configured storage root.

## Image object

`data.image`:

```json
{
  "id": 1,
  "url": "http://127.0.0.1:5173/uploads/ab/cd/0123456789abcdef0123456789ab.jpg",
  "mime_type": "image/jpeg",
  "size_bytes": 12345,
  "created_at": "2026-12-07T12:00:00Z"
}
```

New object keys include the image extension so Nginx/Vite can return the correct
`Content-Type`. `sha256` and `storage_schema_version` are internal metadata and
are not exposed in the public image JSON.

## POST /api/v1/images/upload

Requires authentication.

- Content type: `multipart/form-data`
- Exactly one file part, field name `file`.
- Allowed: JPEG, PNG, GIF, WebP.
- Filename extension, declared part Content-Type and magic bytes must agree.
- Empty files rejected; maximum is `storage.max_object_bytes` (default 10 MiB).
- The gateway body limit must be above the image limit plus multipart overhead.

Example:

```bash
curl -X POST http://127.0.0.1:8080/api/v1/images/upload \
  -H "Authorization: Bearer $TOKEN" \
  -F "file=@photo.jpg;type=image/jpeg"
```

Success: `201` with the image object.

Errors: `400` malformed multipart/unsupported or mismatched image/too large,
`401` missing/invalid token, `503` storage or database unavailable,
`500` unexpected internal failure.

## GET /api/v1/images/{media_id}

Public metadata. Does not stream the image bytes.

Success: `200` with the image object. Errors: `400` invalid id, `404` not found
or deleted.

## Image download

`data.image.url` is both the display and download source. The browser fetches
the binary directly from Nginx/static storage; bRPC deliberately does not proxy
image bytes. The web client uses a blob download so the saved filename is
`imagenote-<media_id>.<extension>` and remains same-origin for `/uploads/*`
URLs.

Integrity tooling:

```bash
scripts/media_storage_tool.py check
scripts/media_storage_tool.py migrate-keys [--apply]
scripts/media_storage_tool.py backfill-checksums [--apply]
```

Do not add a bRPC `/download` endpoint for image bytes. If a server-controlled
attachment header is required later, implement it in Nginx or object storage,
not in the application gateway.

## DELETE /api/v1/images/{media_id}

Requires authentication and ownership.

Success: `200` with `data:{}`. The object is deleted from storage and the
metadata row is removed. A deletion in progress is not visible to GET.

Errors: `401` unauthenticated, `403` not the owner, `404` not found,
`503` storage/database unavailable.

## Phase 3 boundary

- No thumbnails or image transformation.
- No EXIF stripping.
- No Note reference check until the Note module exists.
- Upload rate limiting is a later hardening item; storage executor bounds
  concurrent work.
