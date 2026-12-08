# ImageNote frontend

Vue 3 + TypeScript + Vite client for the ImageNote bRPC backend.

## Stack

- Vue 3 (`<script setup>`), Vue Router 4, Pinia
- TypeScript 5.7, Vite 6
- Vitest 3 for unit tests

## Development

From the repository root, one command starts MySQL, Redis, the backend and this
Vite server:

```bash
./scripts/start_all.sh
```

Stop them with `./scripts/stop_all.sh` (or `--keep-deps` to leave MySQL/Redis
running). The manual frontend-only workflow is below.

Requirements: Node.js 20+ and npm. The backend gateway must listen on
`http://127.0.0.1:8080`.

```bash
cd frontend
npm install
npm run dev
```

Open <http://127.0.0.1:5173>. Vite proxies `/api` to the bRPC gateway and, in
development only, serves uploaded objects from `../var/uploads` at `/uploads/*`
(override the root with `IMAGENOTE_UPLOAD_ROOT`).

Set the backend’s image base URL accordingly in `config/imagenote.conf`:

```ini
storage.public_base_url=http://127.0.0.1:5173/uploads
```

Production must point this at the Nginx origin instead; image bytes are served
by Nginx/static storage, never by bRPC. See
`deploy/nginx/imagenote.conf.example`.

## Scripts

```bash
npm run dev        # Vite dev server on :5173
npm run typecheck  # vue-tsc --noEmit
npm test           # Vitest unit tests
npm run build      # typecheck + production bundle in dist/
npm run preview    # preview the built bundle
```

## Routes

| Path | View | Auth |
|---|---|---|
| `/` | latest notes feed | public |
| `/login`, `/register` | authentication | guest only |
| `/notes/new` | composer | required |
| `/notes/:id` | note detail, images, likes, comments | public (writes require login) |
| `/notes/:id/edit` | composer in edit mode | required |
| `/users/:id` | profile and user notes | public |
| `/*` | not found | public |

Route metadata (`requiresAuth`, `guestOnly`) is enforced in
`src/router/index.ts`; the backend remains the authority for ownership and
authentication.

## API and state

- `src/api/client.ts` unwraps the `{code,message,data,request_id}` envelope,
  raises typed `ApiError`s, and broadcasts `imagenote:unauthorized` on `401`.
- Tokens live in `sessionStorage` (`imagenote.token`). See
  `docs/adr/0006-frontend-token-storage.md` for the XSS trade-off and the
  HttpOnly-cookie migration path.
- `src/stores/auth.ts` restores `/user/me` on startup; `users.ts` and `media.ts`
  cache author and image lookups used by cards and grids.
- Uploads use `XMLHttpRequest` to expose progress, then the note is created
  with ordered `media_ids`.

## Tests

Vitest currently covers envelope handling and formatting helpers. Component and
end-to-end tests are not included in Phase 6; the main flows are exercised by
the backend smoke scripts and manual browser checks.

## Known limitations

- No token refresh, password change, or account deletion UI.
- Comment list uses the backend’s bounded `limit` (no cursor pagination yet).
- No SSR and no server-side rendering of note text; all user text is treated as
  plain text.
