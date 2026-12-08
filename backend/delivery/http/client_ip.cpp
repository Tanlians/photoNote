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
