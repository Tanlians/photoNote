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
