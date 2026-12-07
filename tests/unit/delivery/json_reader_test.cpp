#include "delivery/http/json_reader.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "shared/error.h"

namespace imagenote {
namespace {

TEST(JsonReaderTest, ParsesObjectAndReadsFields) {
  auto reader = JsonReader::Parse(R"({"username":"alice","id":42})");
  ASSERT_TRUE(reader.ok()) << reader.error().detail;
  EXPECT_TRUE(reader.value().Has("username"));
  EXPECT_FALSE(reader.value().Has("missing"));

  const auto username = reader.value().GetString("username");
  ASSERT_TRUE(username.ok());
  EXPECT_EQ(username.value(), "alice");

  const auto id = reader.value().GetUInt64("id");
  ASSERT_TRUE(id.ok());
  EXPECT_EQ(id.value(), 42u);
}

TEST(JsonReaderTest, RejectsMalformedJson) {
  const auto reader = JsonReader::Parse("{");
  ASSERT_FALSE(reader.ok());
  EXPECT_EQ(reader.error().code, ErrorCode::kInvalidArgument);
}

TEST(JsonReaderTest, RejectsNonObjectRoot) {
  const auto reader = JsonReader::Parse(R"(["alice"])");
  ASSERT_FALSE(reader.ok());
  EXPECT_EQ(reader.error().code, ErrorCode::kInvalidArgument);
}

TEST(JsonReaderTest, RejectsEmbeddedNul) {
  std::string body = "{\"username\":\"ali";
  body.push_back('\0');
  body += "ce\"}";
  const auto reader = JsonReader::Parse(body);
  ASSERT_FALSE(reader.ok());
  EXPECT_EQ(reader.error().code, ErrorCode::kInvalidArgument);
}

TEST(JsonReaderTest, ReportsMissingAndWronglyTypedFields) {
  const auto reader = JsonReader::Parse(R"({"username":7,"n":"x"})");
  ASSERT_TRUE(reader.ok());

  const auto missing = reader.value().GetString("display_name");
  ASSERT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kInvalidArgument);

  const auto wrong_type = reader.value().GetString("username");
  ASSERT_FALSE(wrong_type.ok());
  EXPECT_EQ(wrong_type.error().code, ErrorCode::kInvalidArgument);

  const auto unsigned_field = reader.value().GetUInt64("n");
  ASSERT_FALSE(unsigned_field.ok());
  EXPECT_EQ(unsigned_field.error().code, ErrorCode::kInvalidArgument);
}

TEST(JsonReaderTest, ReadsNonNegativeInteger) {
  const auto reader = JsonReader::Parse(R"({"n":0})");
  ASSERT_TRUE(reader.ok());
  const auto value = reader.value().GetUInt64("n");
  ASSERT_TRUE(value.ok());
  EXPECT_EQ(value.value(), 0u);
}

TEST(JsonReaderTest, ReadsUnsignedIntegerArray) {
  const auto reader = JsonReader::Parse(R"({"ids":[1,2,0]})");
  ASSERT_TRUE(reader.ok());
  const auto values = reader.value().GetUInt64Array("ids");
  ASSERT_TRUE(values.ok());
  ASSERT_EQ(values.value().size(), 3u);
  EXPECT_EQ(values.value()[0], 1u);
  EXPECT_EQ(values.value()[1], 2u);
  EXPECT_EQ(values.value()[2], 0u);

  const auto not_array = JsonReader::Parse(R"({"ids":"x"})");
  ASSERT_TRUE(not_array.ok());
  EXPECT_FALSE(not_array.value().GetUInt64Array("ids").ok());

  const auto negative = JsonReader::Parse(R"({"ids":[1,-1]})");
  ASSERT_TRUE(negative.ok());
  EXPECT_FALSE(negative.value().GetUInt64Array("ids").ok());
}

}  // namespace
}  // namespace imagenote
