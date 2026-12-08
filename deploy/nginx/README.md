# Nginx example

For local development, use the project-local Nginx scripts instead of installing
system-wide:

```bash
./scripts/start_all.sh --with-nginx
# or, when the backend is already running:
./scripts/start_nginx.sh
```

This extracts Nginx into `.deps/nginx-root` (no sudo), serves `frontend/dist`,
proxies API/health endpoints to bRPC, serves `var/uploads`, and listens on
`8088`. The generated config is `var/nginx/nginx.conf`.

`imagenote.conf.example` is a production-style `server {}` block intended to be
included inside an `http {}` block. Before including it, define the rate-limit zones in the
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

For HTTPS, use `imagenote-tls.conf.example`: it redirects port 80 to 443,
terminates TLS with a certbot/Let's Encrypt certificate, enables HSTS and keeps
bRPC on loopback HTTP. Replace `photo.example.com`, the certificate paths and
the static/upload paths before validating.

Nginx was not installed in the development environment, so these files are
templates rather than locally validated deployments. Run `nginx -t` on the
target host before reloading.
