#include "delivery/http/handlers/health_handler.h"

#include <gtest/gtest.h>
#include <json2pb/rapidjson.h>

#include <string>
#include <utility>
#include <vector>

#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace {

butil::rapidjson::Document Parse(const std::string& body) {
  butil::rapidjson::Document document;
  document.Parse(body.c_str());
  EXPECT_FALSE(document.HasParseError());
  return document;
}

Status OkProbe() {
  return Status::Ok();
}

Status FailProbe() {
  return Status::Err(Error{ErrorCode::kUnavailable, "secret database unavailable", "", ""});
}

TEST(HealthHandlerTest, LiveReturnsOkAndVersion) {
  HealthHandler handler({}, "test-version");
  HttpRequestContext context;
  context.request_id = "req-live";
  HttpResponse response;

  EXPECT_TRUE(handler.Live(context, response).ok());
  EXPECT_EQ(response.status, 200);
  const auto document = Parse(response.body);
  EXPECT_EQ(document["code"].GetInt(), 0);
  EXPECT_STREQ(document["data"]["status"].GetString(), "ok");
  EXPECT_STREQ(document["data"]["version"].GetString(), "test-version");
  EXPECT_STREQ(document["request_id"].GetString(), "req-live");
}

TEST(HealthHandlerTest, ReadyReturns200WhenAllProbesPass) {
  std::vector<ReadinessProbe> probes{{"mysql", OkProbe}, {"redis", OkProbe}};
  HealthHandler handler(std::move(probes), "v");
  HttpRequestContext context;
  context.request_id = "req-ready";
  HttpResponse response;

  EXPECT_TRUE(handler.Ready(context, response).ok());
  EXPECT_EQ(response.status, 200);
  const auto document = Parse(response.body);
  EXPECT_STREQ(document["data"]["status"].GetString(), "ready");
  EXPECT_STREQ(document["data"]["checks"]["mysql"].GetString(), "ok");
  EXPECT_STREQ(document["data"]["checks"]["redis"].GetString(), "ok");
}

TEST(HealthHandlerTest, ReadyReturns503AndHidesProbeErrorText) {
  std::vector<ReadinessProbe> probes{{"mysql", OkProbe}, {"redis", FailProbe}};
  HealthHandler handler(std::move(probes), "v");
  HttpRequestContext context;
  context.request_id = "req-not-ready";
  HttpResponse response;

  EXPECT_TRUE(handler.Ready(context, response).ok());
  EXPECT_EQ(response.status, 503);
  const auto document = Parse(response.body);
  EXPECT_STREQ(document["data"]["status"].GetString(), "degraded");
  EXPECT_STREQ(document["data"]["checks"]["mysql"].GetString(), "ok");
  EXPECT_STREQ(document["data"]["checks"]["redis"].GetString(), "unavailable");
  EXPECT_EQ(response.body.find("secret database unavailable"), std::string::npos);
}

}  // namespace
}  // namespace imagenote
