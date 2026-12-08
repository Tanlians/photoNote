# HTTPS Upgrade Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Serve the Vue app, API, and uploaded images over HTTPS with Nginx TLS termination, while keeping bRPC and MySQL/Redis private and correctly preserving the real client IP behind the proxy.

**Architecture:** Nginx terminates TLS on ports 80/443 and serves `frontend/dist` and uploaded images directly. It proxies `/api/`, `/healthz`, and `/readyz` to bRPC on `127.0.0.1:8080` over plain HTTP. bRPC is bound to loopback, trusts `X-Real-IP` only from the loopback proxy, and continues to use MySQL/Redis internally. Certificates are issued by certbot/Let's Encrypt and renewed by a systemd timer with an Nginx reload hook.

**Tech Stack:** Ubuntu 22.04, Nginx, certbot/Let's Encrypt, C++17/bRPC, Vue/Vite, curl/openssl, Python load tester.

---

## Current state and problems to solve

- Nginx is not installed on the current development VM.
- The backend currently listens on `0.0.0.0:8080` and the internal bRPC port on `0.0.0.0:8081`.
- `GatewayService` derives `client_ip` from `controller->remote_side()`. Behind Nginx every request would appear as `127.0.0.1`, breaking per-IP login rate limiting and access logs.
- `LocalFileStorage` creates object files with mode `0600` and directories `0750`. An Nginx worker running as `www-data` cannot read those files. This must be fixed before direct Nginx image serving works.
- `storage.public_base_url` must change from HTTP/Vite to the HTTPS Nginx origin, otherwise the frontend will load images over HTTP and trigger mixed-content blocking.
- No public certificate can be issued for a bare IP in the common public-CA flow. A domain is required for Let's Encrypt; LAN-only deployments need an internal CA/self-signed cert and browser trust.

**Out of scope for this plan:** microservice split, Kubernetes, CDN/object storage, HttpOnly cookie migration. Those remain separate decisions.

---

## Task 0: Confirm deployment inputs and write the ADR

**Files:**
- Create: `docs/adr/0010-https-termination.md`
- Read: `deploy/nginx/imagenote-tls.conf.example`

- [ ] **Step 1: Confirm the inputs**

Record concrete values in the shell where the deployment will run:

```bash
export DOMAIN=photo.example.com
export TLS_EMAIL=admin@example.com
export APP_ROOT=/home/land/lllttt/bbrpc
export APP_USER="$(id -un)"
export FRONTEND_ROOT=/srv/photoNote/frontend
export UPLOAD_ROOT=/srv/photoNote/uploads
export CERT_DIR="/etc/letsencrypt/live/${DOMAIN}"
```

Replace `photo.example.com` and `admin@example.com` with the real domain and email before running any certificate command. If using an internal CA, set `CERT_DIR` to that CA's certificate directory instead.

- [ ] **Step 2: Write the ADR**

Create `docs/adr/0010-https-termination.md`:

```markdown
# ADR 0010: HTTPS termination at Nginx

- Status: Accepted (2026-12-07)
- Context: The current service is HTTP-only. bRPC is not intended to be the
  public TLS endpoint; the frontend, API, uploads and health endpoints share one
  browser origin.
- Scope: HTTPS termination, certificate lifecycle and proxy hardening.

## Decisions

1. Nginx terminates TLS on 80/443. Port 80 redirects to 443.
2. bRPC stays on loopback HTTP at 127.0.0.1:8080; internal bRPC ops stay on
   127.0.0.1:8081.
3. Nginx serves frontend/dist and uploads directly. Image bytes never transit
   bRPC.
4. The backend trusts X-Real-IP only when the TCP peer equals the configured
   `server.trusted_proxy_ip`; otherwise remote_side is used.
5. Uploaded objects and directories become Nginx-readable (0644/0755). The
   `.tmp` directory stays 0700.
6. HSTS starts with a short max-age and is raised after HTTPS is verified.
7. Certificates are renewed by certbot.timer with an Nginx reload deploy hook.

## Consequences

- TLS and certificate operations are concentrated at one edge component.
- bRPC remains simple HTTP internally and must be firewalled/loopback-bound.
- Client IP logging and login rate limiting remain correct behind the proxy.
- Local development can keep using Vite HTTP; production uses Nginx HTTPS.
```

- [ ] **Step 3: Verify the file and commit**

```bash
test -f docs/adr/0010-https-termination.md
git add docs/adr/0010-https-termination.md
git commit -m "docs: record HTTPS termination decision"
```

Expected: `test` exits 0; commit contains only the ADR.

---

## Task 1: Add backend config for bind host and trusted proxy

**Files:**
- Modify: `backend/platform/config/app_config.h`
- Modify: `backend/platform/config/config_loader.cpp`
- Modify: `config/imagenote.conf.example`
- Modify: `tests/unit/config/config_loader_test.cpp`

- [ ] **Step 1: Write failing config tests**

In `tests/unit/config/config_loader_test.cpp`, add to `AppConfigDefaultsMatchContract`:

```cpp
EXPECT_TRUE(config.server.bind_host.empty());
EXPECT_TRUE(config.server.trusted_proxy_ip.empty());
```

Add to `ParsesEveryKeyAndAppliesMysqlPasswordFromEnv` input:

```cpp
"server.bind_host=127.0.0.1\n"
"server.trusted_proxy_ip=127.0.0.1\n"
```

Add assertions:

```cpp
EXPECT_EQ(config.server.bind_host, "127.0.0.1");
EXPECT_EQ(config.server.trusted_proxy_ip, "127.0.0.1");
```

- [ ] **Step 2: Run the test to verify it fails**

```bash
source ./env.sh
cmake --build build --target config_loader_test
./build/tests/config_loader_test --gtest_filter='ConfigLoaderTest.*'
```

Expected: compilation fails because `bind_host`/`trusted_proxy_ip` do not exist, or assertions fail.

- [ ] **Step 3: Add the config fields**

In `backend/platform/config/app_config.h`, add to `ServerConfig`:

```cpp
// Empty means bRPC's default IP_ANY bind. Production behind Nginx sets
// 127.0.0.1 so only the local proxy can reach the API.
std::string bind_host;
// Empty disables X-Real-IP trust. Set to the proxy's source IP (127.0.0.1
// for same-host Nginx) to preserve the real client IP in logs/rate limits.
std::string trusted_proxy_ip;
```

- [ ] **Step 4: Parse the keys**

In `backend/platform/config/config_loader.cpp`, after the `server.internal_port` block:

```cpp
if (key == "server.bind_host") {
  config.server.bind_host = entry.value;
  return Status::Ok();
}
if (key == "server.trusted_proxy_ip") {
  config.server.trusted_proxy_ip = entry.value;
  return Status::Ok();
}
```

Do not add these as secrets; they are addresses, not credentials.

- [ ] **Step 5: Document the example config**

In `config/imagenote.conf.example`, after `server.internal_port`:

```ini
# Production behind Nginx: bind the API to loopback and trust only the local
# proxy's X-Real-IP. Leave empty when Vite or another host connects directly.
server.bind_host=127.0.0.1
server.trusted_proxy_ip=127.0.0.1
```

- [ ] **Step 6: Run the test and commit**

```bash
source ./env.sh
cmake --build build --target config_loader_test
./build/tests/config_loader_test --gtest_filter='ConfigLoaderTest.*'
git add backend/platform/config/app_config.h backend/platform/config/config_loader.cpp \
  config/imagenote.conf.example tests/unit/config/config_loader_test.cpp
git commit -m "feat(config): add bind host and trusted proxy settings"
```

Expected: all `ConfigLoaderTest.*` tests pass.

---

## Task 2: Preserve the real client IP behind Nginx

**Files:**
- Create: `backend/delivery/http/client_ip.h`
- Create: `backend/delivery/http/client_ip.cpp`
- Modify: `backend/delivery/http/gateway_service.h`
- Modify: `backend/delivery/http/gateway_service.cpp`
- Modify: `backend/delivery/http/CMakeLists.txt`
- Modify: `backend/app/application.cpp:343`
- Create: `tests/unit/delivery/client_ip_test.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing test**

Create `tests/unit/delivery/client_ip_test.cpp`:

```cpp
#include <gtest/gtest.h>

#include <map>
#include <string>

#include "delivery/http/client_ip.h"

namespace imagenote {
namespace {

TEST(ClientIpTest, UsesRemoteIpWhenNoTrustedProxyIsConfigured) {
  const std::map<std::string, std::string> headers{{"x-real-ip", "203.0.113.9"}};
  EXPECT_EQ(ResolveClientIp("198.51.100.7", headers, ""), "198.51.100.7");
}

TEST(ClientIpTest, UsesRemoteIpWhenPeerIsNotTheTrustedProxy) {
  const std::map<std::string, std::string> headers{{"x-real-ip", "203.0.113.9"}};
  EXPECT_EQ(ResolveClientIp("198.51.100.7", headers, "127.0.0.1"), "198.51.100.7");
}

TEST(ClientIpTest, UsesValidRealIpFromTheTrustedProxy) {
  const std::map<std::string, std::string> headers{{"x-real-ip", "203.0.113.9"}};
  EXPECT_EQ(ResolveClientIp("127.0.0.1", headers, "127.0.0.1"), "203.0.113.9");
}

TEST(ClientIpTest, FallsBackWhenRealIpIsMissingOrInvalid) {
  const std::map<std::string, std::string> missing;
  EXPECT_EQ(ResolveClientIp("127.0.0.1", missing, "127.0.0.1"), "127.0.0.1");

  const std::map<std::string, std::string> invalid{{"x-real-ip", "not-an-ip"}};
  EXPECT_EQ(ResolveClientIp("127.0.0.1", invalid, "127.0.0.1"), "127.0.0.1");
}

}  // namespace
}  // namespace imagenote
```

Add to `tests/CMakeLists.txt` after `gateway_core_test`:

```cmake
imagenote_add_unit_test(client_ip_test unit/delivery/client_ip_test.cpp)
target_link_libraries(client_ip_test PRIVATE imagenote_delivery_http)
```

- [ ] **Step 2: Run the test to verify it fails**

```bash
source ./env.sh
cmake --build build --target client_ip_test
```

Expected: compilation fails because `delivery/http/client_ip.h` does not exist.

- [ ] **Step 3: Implement the resolver**

Create `backend/delivery/http/client_ip.h`:

```cpp
#ifndef IMAGENOTE_DELIVERY_HTTP_CLIENT_IP_H_
#define IMAGENOTE_DELIVERY_HTTP_CLIENT_IP_H_

#include <map>
#include <string>
#include <string_view>

namespace imagenote {

// Uses X-Real-IP only when the TCP peer is the configured trusted proxy.
// Invalid or missing headers fall back to the actual peer address.
std::string ResolveClientIp(std::string_view remote_ip,
                            const std::map<std::string, std::string>& headers,
                            std::string_view trusted_proxy_ip);

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_CLIENT_IP_H_
```

Create `backend/delivery/http/client_ip.cpp`:

```cpp
#include "delivery/http/client_ip.h"

#include <butil/endpoint.h>

#include <string>

namespace imagenote {

std::string ResolveClientIp(std::string_view remote_ip,
                            const std::map<std::string, std::string>& headers,
                            std::string_view trusted_proxy_ip) {
  if (trusted_proxy_ip.empty() || remote_ip != trusted_proxy_ip) {
    return std::string(remote_ip);
  }
  const auto it = headers.find("x-real-ip");
  if (it == headers.end()) {
    return std::string(remote_ip);
  }
  butil::ip_t parsed;
  if (butil::str2ip(it->second.c_str(), &parsed) != 0) {
    return std::string(remote_ip);
  }
  return butil::ip2str(parsed).c_str();
}

}  // namespace imagenote
```

Add `client_ip.cpp` to `imagenote_delivery_http` in
`backend/delivery/http/CMakeLists.txt`.

- [ ] **Step 4: Wire the resolver into GatewayService**

In `backend/delivery/http/gateway_service.h`, add `#include <string>` and change
the constructor:

```cpp
explicit GatewayService(GatewayCore& core, std::string trusted_proxy_ip);
```

Add member:

```cpp
std::string trusted_proxy_ip_;
```

In `backend/delivery/http/gateway_service.cpp`:

```cpp
#include "delivery/http/client_ip.h"

GatewayService::GatewayService(GatewayCore& core, std::string trusted_proxy_ip)
    : core_(core), trusted_proxy_ip_(std::move(trusted_proxy_ip)) {
}
```

Replace the `client_ip` assignment with:

```cpp
const std::string remote_ip = butil::ip2str(controller->remote_side().ip).c_str();
request.client_ip = ResolveClientIp(remote_ip, request.headers, trusted_proxy_ip_);
```

In `backend/app/application.cpp`, change:

```cpp
gateway_service_ = new GatewayService(*gateway_core_);
```

to:

```cpp
gateway_service_ =
    new GatewayService(*gateway_core_, config_.server.trusted_proxy_ip);
```

- [ ] **Step 5: Build, run tests, and commit**

```bash
source ./env.sh
cmake --build build --target client_ip_test gateway_core_test imagenote_server
ctest --test-dir build --output-on-failure -R 'client_ip_test|gateway_core_test|config_loader_test'
git add backend/delivery/http/client_ip.h backend/delivery/http/client_ip.cpp \
  backend/delivery/http/gateway_service.h backend/delivery/http/gateway_service.cpp \
  backend/delivery/http/CMakeLists.txt backend/app/application.cpp \
  tests/unit/delivery/client_ip_test.cpp tests/CMakeLists.txt
git commit -m "feat(http): trust X-Real-IP only from the configured proxy"
```

Expected: all selected tests pass.

---

## Task 3: Bind bRPC to loopback in production

**Files:**
- Modify: `backend/app/server_config.h`
- Modify: `backend/app/server_config.cpp`
- Modify: `backend/app/application.cpp`
- Modify: `tests/unit/app/server_config_test.cpp`

- [ ] **Step 1: Write the failing helper test**

In `tests/unit/app/server_config_test.cpp`, add:

```cpp
TEST(ServerConfigTest, BuildsListenEndpointFromBindHost) {
  ServerConfig config;
  config.bind_host = "127.0.0.1";
  config.port = 8080;
  EXPECT_EQ(BuildListenEndpoint(config), "127.0.0.1:8080");

  config.bind_host.clear();
  EXPECT_TRUE(BuildListenEndpoint(config).empty());
}
```

Add `#include <string>` to `backend/app/server_config.h`, then add the
declaration:

```cpp
std::string BuildListenEndpoint(const ServerConfig& config);
```

- [ ] **Step 2: Run the test to verify it fails**

```bash
source ./env.sh
cmake --build build --target server_config_test
./build/tests/server_config_test --gtest_filter='ServerConfigTest.*'
```

Expected: compilation fails because `BuildListenEndpoint` is not defined.

- [ ] **Step 3: Implement the helper**

In `backend/app/server_config.cpp`:

```cpp
std::string BuildListenEndpoint(const ServerConfig& config) {
  if (config.bind_host.empty()) {
    return {};
  }
  return config.bind_host + ":" + std::to_string(config.port);
}
```

In `backend/app/application.cpp`, replace:

```cpp
if (server_.Start(config_.server.port, &options) != 0) {
```

with:

```cpp
const std::string listen_endpoint = BuildListenEndpoint(config_.server);
const int start_result = listen_endpoint.empty()
                             ? server_.Start(config_.server.port, &options)
                             : server_.Start(listen_endpoint.c_str(), &options);
if (start_result != 0) {
```

Keep the existing error return after it. Add `<string>` to `application.cpp` if not already present.

- [ ] **Step 4: Build, run tests, and smoke**

```bash
source ./env.sh
cmake --build build --target server_config_test imagenote_server
ctest --test-dir build --output-on-failure -R 'server_config_test'
./scripts/smoke_phase1.sh
git add backend/app/server_config.h backend/app/server_config.cpp backend/app/application.cpp \
  tests/unit/app/server_config_test.cpp
git commit -m "feat(server): allow binding bRPC to loopback"
```

Expected: test and Phase 1 smoke pass.

---

## Task 4: Make uploaded objects readable by Nginx

**Files:**
- Modify: `backend/platform/storage/local_file_storage.cpp`
- Modify: `tests/unit/storage/local_file_storage_test.cpp`

- [ ] **Step 1: Add a failing POSIX permission test**

At the end of `tests/unit/storage/local_file_storage_test.cpp`, add the include:

```cpp
#include <sys/stat.h>
```

Then add:

```cpp
TEST(LocalFileStoragePosixTest, CreatesReadableFilesAndDirectories) {
  const mode_t previous_umask = umask(0022);
  TempDir dir;
  PosixFileSystem fs;
  FakeRandom random;
  NoopLogger logger;
  auto created = LocalFileStorage::Create(Config(dir.File("public")), fs, random, logger);
  ASSERT_TRUE(created.ok()) << created.error().detail;
  auto storage = std::move(created).value();

  const ObjectKey key = NewKey(random);
  ASSERT_TRUE(PutSync(*storage, key, "public-image").ok());
  const auto path = dir.File("public") / key.value();
  const auto perms = std::filesystem::status(path).permissions();
  EXPECT_NE(perms & std::filesystem::perms::others_read, std::filesystem::perms::none);
  EXPECT_EQ(perms & std::filesystem::perms::others_write, std::filesystem::perms::none);
  umask(previous_umask);
}
```

- [ ] **Step 2: Run the test to verify it fails**

```bash
source ./env.sh
cmake --build build --target local_file_storage_test
./build/tests/local_file_storage_test --gtest_filter='LocalFileStoragePosixTest.*'
```

Expected: FAIL because files are created with `0600` and directories with `0750`.

- [ ] **Step 3: Change object and directory modes**

In `backend/platform/storage/local_file_storage.cpp`:

```cpp
const Status root_created = fs.CreateDirectories(config.root, 0755);
```

```cpp
const Status parent_created = fs_.CreateDirectories(final_path.parent_path(), 0755);
```

```cpp
auto opened = fs_.OpenExclusive(temporary, 0644);
```

Leave `.tmp` at `0700`: it can contain partially written uploads and must not be
served.

Add a comment above the file mode:

```cpp
// Object bytes are served by Nginx and are public by URL; group/other write
// access stays off. The temporary directory remains 0700.
```

- [ ] **Step 4: Build, run tests, and commit**

```bash
source ./env.sh
cmake --build build --target local_file_storage_test
ctest --test-dir build --output-on-failure -R local_file_storage_test
git add backend/platform/storage/local_file_storage.cpp \
  tests/unit/storage/local_file_storage_test.cpp
git commit -m "fix(storage): make public objects readable by Nginx"
```

Expected: storage tests pass, including the new permission case.

---

## Task 5: Finalize the Nginx HTTPS configuration

**Files:**
- Modify: `deploy/nginx/imagenote-tls.conf.example`
- Modify: `deploy/nginx/README.md`

- [ ] **Step 1: Add health proxy locations**

In `deploy/nginx/imagenote-tls.conf.example`, add before `location /api/`:

```nginx
    location = /healthz {
        proxy_http_version 1.1;
        proxy_set_header Host $host;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto $scheme;
        proxy_pass http://127.0.0.1:8080;
    }

    location = /readyz {
        proxy_http_version 1.1;
        proxy_set_header Host $host;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto $scheme;
        proxy_pass http://127.0.0.1:8080;
    }
```

Without these, `/healthz` and `/readyz` fall into the SPA fallback and return
`index.html`.

- [ ] **Step 2: Add X-Forwarded-Host and keepalive headers**

In both API/location blocks, add:

```nginx
        proxy_set_header X-Forwarded-Host $host;
        proxy_set_header Connection "";
```

- [ ] **Step 3: Start HSTS conservatively**

Change:

```nginx
add_header Strict-Transport-Security "max-age=31536000; includeSubDomains" always;
```

to:

```nginx
# Raise to 31536000 after one week of verified HTTPS operation.
add_header Strict-Transport-Security "max-age=86400" always;
```

- [ ] **Step 4: Document the deployment paths and certificate modes**

In `deploy/nginx/README.md`, add:

```markdown
## HTTPS deployment

Use `imagenote-tls.conf.example`. Replace `photo.example.com` and the
certificate paths, and ensure these paths exist:

- `/srv/photoNote/frontend` ← `frontend/dist`
- `/srv/photoNote/uploads` ← `storage.root`

The public CA flow requires a DNS name. For LAN-only use, install an internal
CA/self-signed certificate in the same `ssl_certificate` paths and distribute
the CA to clients; browsers will warn for untrusted self-signed certificates.

Validate before reload:

```bash
sudo nginx -t
sudo systemctl reload nginx
```
```

- [ ] **Step 5: Validate syntax on a host with Nginx**

```bash
sudo nginx -t
```

Expected: `syntax is ok` and `test is successful`. This cannot be run on the
current VM until Nginx is installed (Task 6).

- [ ] **Step 6: Commit**

```bash
git add deploy/nginx/imagenote-tls.conf.example deploy/nginx/README.md
git commit -m "docs(nginx): finalize HTTPS proxy example"
```

---

## Task 6: Install Nginx and issue/renew certificates

**Files:**
- Create: `deploy/nginx/renew-hook.sh.example`
- Modify: `deploy/nginx/README.md`

- [ ] **Step 1: Create the renewal hook example**

Create `deploy/nginx/renew-hook.sh.example`:

```sh
#!/bin/sh
set -eu
/usr/sbin/nginx -t
/bin/systemctl reload nginx
```

- [ ] **Step 2: Install Nginx and certbot**

```bash
sudo apt-get update
sudo apt-get install -y nginx certbot python3-certbot-nginx
sudo systemctl enable --now nginx
```

- [ ] **Step 3: Issue the certificate**

```bash
export DOMAIN=photo.example.com
export TLS_EMAIL=admin@example.com
sudo certbot certonly --nginx \
  -d "${DOMAIN}" \
  --email "${TLS_EMAIL}" \
  --agree-tos --no-eff-email
```

Expected: `/etc/letsencrypt/live/${DOMAIN}/fullchain.pem` and `privkey.pem`
exist. If a corporate certificate is used, copy it to `${CERT_DIR}` instead and
skip the certbot issuance command.

- [ ] **Step 4: Install the reload hook**

```bash
sudo install -d -m 0755 /etc/letsencrypt/renewal-hooks/deploy
sudo install -m 0755 deploy/nginx/renew-hook.sh.example \
  /etc/letsencrypt/renewal-hooks/deploy/reload-nginx.sh
```

- [ ] **Step 5: Verify renewal**

```bash
sudo certbot renew --dry-run
systemctl list-timers --all | grep certbot
```

Expected: dry-run succeeds and `certbot.timer` is scheduled.

- [ ] **Step 6: Commit the hook example**

```bash
git add deploy/nginx/renew-hook.sh.example deploy/nginx/README.md
git commit -m "docs(nginx): add certificate renewal hook"
```

---

## Task 7: Deploy the frontend/uploads and switch the backend to HTTPS origin

**Files:**
- Runtime/ignored: `config/imagenote.conf`
- Runtime: `/srv/photoNote/frontend`, `/srv/photoNote/uploads`
- Runtime: `/etc/nginx/conf.d/00-imagenote-zones.conf`
- Runtime: `/etc/nginx/conf.d/photoNote.conf`

- [ ] **Step 1: Take a backup and build/publish the frontend**

```bash
export APP_ROOT=/home/land/lllttt/bbrpc
export APP_USER="$(id -un)"
export FRONTEND_ROOT=/srv/photoNote/frontend
export UPLOAD_ROOT=/srv/photoNote/uploads

cd "${APP_ROOT}"
./scripts/backup.sh
cd "${APP_ROOT}/frontend"
npm ci
npm run build
sudo install -d -m 0755 "${FRONTEND_ROOT}" "${UPLOAD_ROOT}"
sudo rsync -a --delete dist/ "${FRONTEND_ROOT}/"
```

- [ ] **Step 2: Move existing uploads and fix permissions**

```bash
cd /home/land/lllttt/bbrpc
sudo rsync -a var/uploads/ /srv/photoNote/uploads/
sudo chown -R "${APP_USER}:${APP_USER}" /srv/photoNote/uploads
sudo find /srv/photoNote/uploads -type d -exec chmod 0755 {} +
sudo find /srv/photoNote/uploads -type f -exec chmod 0644 {} +
```

After Task 4, newly uploaded files are already `0644`; this fixes existing
objects created with the old `0600` mode.

- [ ] **Step 3: Update the runtime config**

Edit `config/imagenote.conf` (gitignored):

```ini
server.bind_host=127.0.0.1
server.trusted_proxy_ip=127.0.0.1

storage.root=/srv/photoNote/uploads
storage.public_base_url=https://photo.example.com/uploads
```

Use the real domain in `storage.public_base_url`.

- [ ] **Step 4: Install the rate-limit zones and disable the default site**

```bash
sudo tee /etc/nginx/conf.d/00-imagenote-zones.conf >/dev/null <<'EOF'
limit_req_zone $binary_remote_addr zone=imagenote_api:10m rate=20r/s;
limit_req_zone $binary_remote_addr zone=imagenote_login:10m rate=5r/s;
EOF
sudo rm -f /etc/nginx/sites-enabled/default
```

- [ ] **Step 5: Render and install the server block**

```bash
export DOMAIN=photo.example.com
export CERT_DIR="/etc/letsencrypt/live/${DOMAIN}"
sed "s#/etc/letsencrypt/live/photo.example.com#${CERT_DIR}#g; s#photo.example.com#${DOMAIN}#g" \
  deploy/nginx/imagenote-tls.conf.example | sudo tee /etc/nginx/conf.d/photoNote.conf >/dev/null
sudo nginx -t
sudo systemctl reload nginx
```

Expected: `nginx -t` passes and reload succeeds.

- [ ] **Step 6: Restart the application**

```bash
cd /home/land/lllttt/bbrpc
./scripts/stop_all.sh --keep-deps
./scripts/start_all.sh
curl -fsS http://127.0.0.1:8080/readyz
```

Expected: backend is ready on loopback. If `start_all.sh` reports that port 8080
is still occupied, check `ss -ltnp` and the PID file before retrying.

- [ ] **Step 7: Verify Nginx ownership of the edge port**

```bash
ss -ltnp | grep -E ':(80|443|8080|8081)\b'
```

Expected: 80/443 are Nginx; 8080/8081 are bound to `127.0.0.1`.

- [ ] **Step 8: Restrict the firewall**

```bash
sudo ufw allow 80/tcp
sudo ufw allow 443/tcp
sudo ufw deny 8080/tcp
sudo ufw deny 8081/tcp
sudo ufw status verbose
```

If the host uses another firewall (nftables/security group), apply the same
policy there: public 80/443 only; 8080/8081 loopback or monitoring network only.

---

## Task 8: Functional verification and HTTPS load test

**Files:**
- No new repository files.
- Results: `/tmp/https-*.json` and `var/load/`.

- [ ] **Step 1: Verify redirect, certificate and headers**

```bash
export DOMAIN=photo.example.com
curl -sS -o /dev/null -w 'http=%{http_code} redirect=%{redirect_url}\n' "http://${DOMAIN}/"
curl -sS -o /dev/null -w 'https=%{http_code}\n' "https://${DOMAIN}/"
curl -sS "https://${DOMAIN}/healthz"
curl -sS "https://${DOMAIN}/readyz"
curl -sSI "https://${DOMAIN}/" | grep -iE 'strict-transport-security|content-security-policy|x-frame-options'
echo | openssl s_client -connect "${DOMAIN}:443" -servername "${DOMAIN}" 2>/dev/null \
  | openssl x509 -noout -subject -dates
```

Expected: HTTP redirects to HTTPS; HTTPS/health/ready return 200; HSTS is
present; certificate dates are valid.

- [ ] **Step 2: Verify the SPA and API through HTTPS**

```bash
curl -fsS "https://${DOMAIN}/" | grep -q 'id="app"'
curl -fsS "https://${DOMAIN}/api/v1/notes?limit=1" | python3 -m json.tool
```

Expected: HTML contains the Vue mount point; API returns `code: 0`.

- [ ] **Step 3: Verify image serving and permissions**

```bash
export DOMAIN=photo.example.com
MEDIA_ID="$(curl -fsS "https://${DOMAIN}/api/v1/notes?limit=1" \
  | python3 -c 'import json,sys; d=json.load(sys.stdin); print(d["data"]["items"][0]["media_ids"][0])')"
MEDIA_URL="$(curl -fsS "https://${DOMAIN}/api/v1/images/${MEDIA_ID}" \
  | python3 -c 'import json,sys; print(json.load(sys.stdin)["data"]["image"]["url"])')"
OBJECT_KEY="${MEDIA_URL#https://${DOMAIN}/uploads/}"
sudo -u www-data test -r "/srv/photoNote/uploads/${OBJECT_KEY}"
curl -fsS -o /dev/null -w 'image=%{http_code} type=%{content_type}\n' "${MEDIA_URL}"
```

If the first note has no media, pick a note ID that does. Expected:
`image=200` and an image content type.

- [ ] **Step 4: Verify the real client IP in logs**

From another machine on the LAN, call the health endpoint:

```bash
curl -fsS "https://${DOMAIN}/healthz"
```

On the server:

```bash
tail -n 5 var/log/imagenote/backend.log
```

Expected: `client_ip` is the LAN client address, not `127.0.0.1`. If it is
`127.0.0.1`, confirm `server.trusted_proxy_ip=127.0.0.1` and that Nginx sends
`X-Real-IP $remote_addr`.

- [ ] **Step 5: Verify login rate limiting still keys the client IP**

From another machine, send repeated bad logins; check the response transitions
from 401 to 429. Then inspect the log for the real client IP. Do not use the
production account; create a disposable user for the test.

- [ ] **Step 6: Run the HTTPS load test**

```bash
./scripts/load_test.py --scenario read \
  --base-url "https://${DOMAIN}" \
  --rate 300 --duration 15 --concurrency 64 \
  --json-out /tmp/https-300.json
```

For a public certificate, Python uses the system CA store. For an internal CA:

```bash
export SSL_CERT_FILE=/path/to/internal-ca.pem
```

Expected baseline after the TLS proxy: 100% success and p99 within the same
order as HTTP. Record the measured numbers; do not promise the HTTP-only
numbers from before TLS.

- [ ] **Step 7: Rollback check**

Before changing production, keep a copy of the previous Nginx config:

```bash
sudo cp /etc/nginx/conf.d/photoNote.conf /etc/nginx/conf.d/photoNote.conf.bak
```

Rollback:

```bash
sudo cp /etc/nginx/conf.d/photoNote.conf.bak /etc/nginx/conf.d/photoNote.conf
sudo nginx -t && sudo systemctl reload nginx
```

Certificate files can stay; restore the backend config only if the storage or
public URL change caused the problem. Do not delete the old uploads directory
during the first rollout.

---

## Task 9: Update documentation and monitoring

**Files:**
- Modify: `README.md`
- Modify: `docs/runbooks/operations.md`
- Modify: `deploy/nginx/README.md`
- Modify: `docs/adr/0010-https-termination.md`

- [ ] **Step 1: Document the final HTTPS URLs**

Update README production section:

```text
https://$DOMAIN/
https://$DOMAIN/api/v1/
https://$DOMAIN/uploads/
```

Document that `8080/8081` remain loopback-only and that local development still
uses Vite HTTP.

- [ ] **Step 2: Document cert monitoring and renewal**

Add to `docs/runbooks/operations.md`:

```bash
export DOMAIN=photo.example.com
sudo certbot renew --dry-run
echo | openssl s_client -connect "${DOMAIN}:443" -servername "${DOMAIN}" 2>/dev/null \
  | openssl x509 -noout -enddate
systemctl list-timers --all | grep certbot
```

Add alerts for certificate expiry and `readyz` failure.

- [ ] **Step 3: Update the ADR with actual results**

Replace the ADR placeholder status line with the deployment date, domain mode
(public CA or internal CA), observed TLS load-test p99, and any remaining
limitations.

- [ ] **Step 4: Run the full verification set and commit**

```bash
source ./env.sh
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
./scripts/format_check.sh
git diff --check
git add README.md docs/runbooks/operations.md deploy/nginx/README.md \
  docs/adr/0010-https-termination.md
git commit -m "docs: publish HTTPS deployment and operations notes"
```

Expected: build, tests, format check and whitespace check pass. Do not claim a
certificate or Nginx deployment is complete unless the target host actually
passed `nginx -t`, issued a certificate, and served an HTTPS image.

---

## Acceptance checklist

- [ ] `http://$DOMAIN/` returns a redirect to HTTPS.
- [ ] `https://$DOMAIN/` serves the Vue app.
- [ ] `https://$DOMAIN/healthz` and `/readyz` return the JSON health payloads.
- [ ] `https://$DOMAIN/api/v1/...` works for read, login, and upload.
- [ ] Images load from `https://$DOMAIN/uploads/...` with no mixed content.
- [ ] `Strict-Transport-Security`, CSP and frame/referrer headers are present.
- [ ] `openssl s_client` shows a valid certificate chain and expiry.
- [ ] `certbot renew --dry-run` succeeds.
- [ ] Backend logs show the real client IP, not `127.0.0.1`.
- [ ] Login rate limiting still returns 429 per real client IP.
- [ ] `8080/8081` are not reachable from the public network.
- [ ] HTTPS 300 QPS read test completes without errors and p99 is recorded.
- [ ] Rollback command restores the previous Nginx config.

## Open prerequisites (must be resolved before execution)

- DNS name and either a public CA email or an internal CA certificate.
- `sudo` access on the target host to install Nginx/certbot.
- Decision on `/srv/photoNote/uploads` as the production storage root (moving
  existing images) versus keeping the current `var/uploads` path with equivalent
  permissions.
- Confirmation that Vite will not be exposed publicly; production uses Nginx.
