# Media API (Phase 3)

All endpoints use the Phase 1 envelope and request-id contract. Authentication
uses `Authorization: Bearer <token>`.

Binary image files are **not** served by bRPC. The API returns a URL served by
Nginx (or later object storage) from the configured storage root.

## Image object

`data.image`:

```json
{
  "id": 1,
  "url": "http://127.0.0.1:8080/uploads/ab/cd/0123456789abcdef0123456789ab",
  "mime_type": "image/jpeg",
  "size_bytes": 12345,
  "created_at": "2026-12-07T12:00:00Z"
}
```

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
