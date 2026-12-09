# ImageNote frontend

Vue 3 + TypeScript + Vite client for the ImageNote bRPC backend.

## Stack

- Vue 3 (`<script setup>`), Vue Router 4, Pinia
- TypeScript 5.7, Vite 6
- Vitest 3 for unit tests
- Pixel visual theme inspired by
  [Pixelium Design](https://github.com/shika-works/pixelium-design), using the
  bundled Fusion Pixel font (SIL OFL 1.1; see `public/fonts/README.md`)

## Development

From the repository root, one command starts MySQL, Redis, the backend and this
Vite server:

```bash
./scripts/start_all.sh
```

Add `--with-nginx` to also serve the production build through the project-local
Nginx on `http://127.0.0.1:8088`; Vite remains available for HMR on `:5173`.
The ready-made image URLs are normalized to `/uploads/*` by the frontend, so
both origins serve images correctly.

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

The Vite dev server (not Nginx) serves `/uploads/*` during local development.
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
| `/` | likes/views ranking panel plus latest notes feed | public |
| `/rankings` | full likes/views ranking with paginated large note entries (`?sort=views`) | public |
| `/login`, `/register` | authentication | guest only |
| `/notes/new` | composer | required |
| `/notes/:id` | note detail, image lightbox, image download, likes, comments | public (writes require login) |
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
- The home page loads `GET /api/v1/rankings` twice: `sort=likes` and
  `sort=views`. Tabs switch the displayed top six without a page reload. The
  selected views tab is reflected as `?rank=views`; likes stays on `/`.
- `/rankings` is the full ranking page. It requests 20 entries at a time and
  follows the API’s opaque `next_cursor` from “加载更多” until `next_cursor` is
  null. The active tab is `?sort=likes` or `?sort=views`; the home panel links
  into the page with the currently selected sort.
- Returning to the home page restores the last ranking tab, feed scroll position
  and loaded page count from `sessionStorage`. Up to 10 feed pages are reloaded
  before the scroll position is restored, so opening a note from deep in the
  feed and coming back does not reset the entry point. The full ranking page
  restores its sort, scroll and loaded page count the same way.
- Note-detail images include a “下载原图” action. It fetches the static
  `/uploads/*` URL as a blob and saves it as `imagenote-<id>.<ext>`; image bytes
  are not proxied through bRPC.
- Clicking an image opens a lightbox with previous/next navigation, `Escape` to
  close, arrow-key navigation, body scroll locking, and the same original-image
  download action.

## Tests

Vitest currently covers envelope handling, formatting helpers and image-download
helpers. Component and end-to-end tests are not included; ranking and lightbox
flows are verified with `npm run typecheck`, `npm test`, `npm run build`, and
manual browser checks against the running backend.

## Known limitations

- No token refresh, password change, or account deletion UI.
- Comment list uses the backend’s bounded `limit` (no cursor pagination yet).
- No SSR and no server-side rendering of note text; all user text is treated as
  plain text.
