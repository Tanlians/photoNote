#include "delivery/http/router.h"

#include <gtest/gtest.h>

#include <string>
#include <utility>

#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace {

Handler OkHandler(std::string body = {}) {
  return [body = std::move(body)](const HttpRequestContext&, HttpResponse& response) {
    response.status = 200;
    response.body = body;
    return Status::Ok();
  };
}

TEST(RouterTest, MatchesExactPathAndMethod) {
  Router router;
  router.Add(HttpMethod::kGet, "/hello", OkHandler("hello"));

  const RouteMatch match = router.Match(HttpMethod::kGet, "/hello");
  ASSERT_EQ(match.kind, RouteMatch::Kind::kFound);
  EXPECT_TRUE(match.params.empty());
}

TEST(RouterTest, CapturesPathParameters) {
  Router router;
  router.Add(HttpMethod::kGet, "/users/:id/notes/:note", OkHandler());

  const RouteMatch match = router.Match(HttpMethod::kGet, "/users/42/notes/7");
  ASSERT_EQ(match.kind, RouteMatch::Kind::kFound);
  EXPECT_EQ(match.params.at("id"), "42");
  EXPECT_EQ(match.params.at("note"), "7");
}

TEST(RouterTest, ReturnsNotFoundForUnknownPath) {
  Router router;
  router.Add(HttpMethod::kGet, "/hello", OkHandler());

  EXPECT_EQ(router.Match(HttpMethod::kGet, "/missing").kind, RouteMatch::Kind::kNotFound);
}

TEST(RouterTest, ReturnsMethodNotAllowedAndAllowedMethods) {
  Router router;
  router.Add(HttpMethod::kPost, "/hello", OkHandler());
  router.Add(HttpMethod::kGet, "/hello", OkHandler());

  const RouteMatch match = router.Match(HttpMethod::kDelete, "/hello");
  ASSERT_EQ(match.kind, RouteMatch::Kind::kMethodNotAllowed);
  ASSERT_EQ(match.allowed.size(), 2u);
  EXPECT_EQ(match.allowed[0], HttpMethod::kGet);
  EXPECT_EQ(match.allowed[1], HttpMethod::kPost);
}

TEST(RouterTest, IgnoresOneTrailingSlash) {
  Router router;
  router.Add(HttpMethod::kGet, "/hello", OkHandler());

  EXPECT_EQ(router.Match(HttpMethod::kGet, "/hello/").kind, RouteMatch::Kind::kFound);
  EXPECT_EQ(router.Match(HttpMethod::kGet, "/").kind, RouteMatch::Kind::kNotFound);
}

TEST(RouterTest, LastRegistrationForSameRouteWins) {
  Router router;
  router.Add(HttpMethod::kGet, "/hello", OkHandler("first"));
  router.Add(HttpMethod::kGet, "/hello", OkHandler("second"));

  HttpResponse response;
  const RouteMatch match = router.Match(HttpMethod::kGet, "/hello");
  ASSERT_EQ(match.kind, RouteMatch::Kind::kFound);
  ASSERT_TRUE(static_cast<bool>(match.handler));
  const Status status = match.handler(HttpRequestContext{}, response);
  EXPECT_TRUE(status.ok());
  EXPECT_EQ(response.body, "second");
}

TEST(RouterTest, CarriesAuthRequirement) {
  Router router;
  router.Add(HttpMethod::kGet, "/public", OkHandler());
  router.Add(HttpMethod::kPost, "/private", OkHandler(), RouteOptions{true});

  EXPECT_FALSE(router.Match(HttpMethod::kGet, "/public").requires_auth);
  EXPECT_TRUE(router.Match(HttpMethod::kPost, "/private").requires_auth);
}

TEST(RouterTest, LastRegistrationAlsoReplacesAuthRequirement) {
  Router router;
  router.Add(HttpMethod::kGet, "/route", OkHandler(), RouteOptions{true});
  router.Add(HttpMethod::kGet, "/route", OkHandler(), RouteOptions{false});

  EXPECT_FALSE(router.Match(HttpMethod::kGet, "/route").requires_auth);
}

TEST(RouterTest, ToStringUsesHttpVerbs) {
  EXPECT_EQ(ToString(HttpMethod::kGet), "GET");
  EXPECT_EQ(ToString(HttpMethod::kPost), "POST");
  EXPECT_EQ(ToString(HttpMethod::kPut), "PUT");
  EXPECT_EQ(ToString(HttpMethod::kPatch), "PATCH");
  EXPECT_EQ(ToString(HttpMethod::kDelete), "DELETE");
  EXPECT_EQ(ToString(HttpMethod::kHead), "HEAD");
  EXPECT_EQ(ToString(HttpMethod::kOptions), "OPTIONS");
}

}  // namespace
}  // namespace imagenote
