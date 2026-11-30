#include "delivery/http/json_response.h"

#include <gtest/gtest.h>
#include <json2pb/rapidjson.h>

#include <string>

#include "delivery/http/json_object.h"
#include "shared/error.h"

namespace imagenote {
namespace {

butil::rapidjson::Document Parse(const std::string& body) {
  butil::rapidjson::Document document;
  document.Parse(body.c_str());
  EXPECT_FALSE(document.HasParseError());
  return document;
}

TEST(JsonResponseTest, SuccessBuildsEnvelopeWithNestedData) {
  JsonObject checks;
  checks.AddString("mysql", "ok");
  checks.AddString("redis", "ok");

  JsonObject data;
  data.AddString("status", "ready");
  data.AddObject("checks", checks);

  const std::string body = JsonResponse::Success(data, "req-123");
  const auto document = Parse(body);
  ASSERT_TRUE(document.IsObject());
  EXPECT_EQ(document["code"].GetInt(), 0);
  EXPECT_STREQ(document["message"].GetString(), "ok");
  EXPECT_STREQ(document["request_id"].GetString(), "req-123");
  ASSERT_TRUE(document["data"].IsObject());
  EXPECT_STREQ(document["data"]["status"].GetString(), "ready");
  ASSERT_TRUE(document["data"]["checks"].IsObject());
  EXPECT_STREQ(document["data"]["checks"]["mysql"].GetString(), "ok");
}

TEST(JsonResponseTest, ErrorBuildsErrorEnvelopeWithoutInternalDetail) {
  const Error error{ErrorCode::kNotFound, "not found", "sensitive database detail", "req-err"};
  const std::string body = JsonResponse::Error(error, "req-err");

  const auto document = Parse(body);
  ASSERT_TRUE(document.IsObject());
  EXPECT_EQ(document["code"].GetInt(), 1004);
  EXPECT_STREQ(document["message"].GetString(), "not found");
  EXPECT_TRUE(document["data"].IsNull());
  EXPECT_STREQ(document["request_id"].GetString(), "req-err");
  EXPECT_EQ(body.find("sensitive database detail"), std::string::npos);
}

TEST(JsonResponseTest, EmptyErrorMessageGetsStableFallback) {
  const Error error{ErrorCode::kInternal, "", "detail", ""};
  const auto document = Parse(JsonResponse::Error(error, "req"));
  EXPECT_STREQ(document["message"].GetString(), "error");
}

TEST(JsonResponseTest, EscapesSpecialCharactersAndUtf8) {
  JsonObject data;
  data.AddString("text", "héllo <&>\n\"quoted\"");
  data.AddInt64("number", 42);
  data.AddBool("ok", true);
  data.AddNull("missing");

  const auto document = Parse(JsonResponse::Success(data, "req"));
  EXPECT_STREQ(document["data"]["text"].GetString(), "héllo <&>\n\"quoted\"");
  EXPECT_EQ(document["data"]["number"].GetInt64(), 42);
  EXPECT_TRUE(document["data"]["ok"].GetBool());
  EXPECT_TRUE(document["data"]["missing"].IsNull());
}

}  // namespace
}  // namespace imagenote
