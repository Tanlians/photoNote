# Nginx example

`imagenote.conf.example` is a `server {}` block intended to be included inside
an `http {}` block. Before including it, define the rate-limit zones in the
surrounding `http {}`:

```nginx
limit_req_zone $binary_remote_addr zone=imagenote_api:10m rate=20r/s;
limit_req_zone $binary_remote_addr zone=imagenote_login:10m rate=5r/s;
```

Then include the server block, adjust these paths, and validate:

- `root /srv/imagenote/frontend` → deployed `frontend/dist`
- `alias /srv/imagenote/uploads/` → `storage.root`

```bash
sudo nginx -t
sudo systemctl reload nginx
```

The example adds SPA history fallback, API proxying, direct upload serving,
edge rate limits, security headers and a loopback-only `/nginx_status` endpoint.

Nginx was not installed in the development environment, so this file is a
template rather than a locally validated deployment. Run `nginx -t` on the
target host before reloading.
