#include "delivery/http/client_ip.h"

#include <gtest/gtest.h>

#include <map>
#include <string>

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
