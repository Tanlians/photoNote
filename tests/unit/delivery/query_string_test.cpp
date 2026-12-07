#include "delivery/http/query_string.h"

#include <gtest/gtest.h>

#include <string>

#include "shared/error.h"

namespace imagenote {
namespace {

TEST(QueryStringTest, ParsesAndDecodesValues) {
  auto params = ParseQueryString("limit=20&cursor=1796032800%3A42&name=hello+world");
  ASSERT_TRUE(params.ok()) << params.error().detail;
  EXPECT_EQ(params.value().at("limit"), "20");
  EXPECT_EQ(params.value().at("cursor"), "1796032800:42");
  EXPECT_EQ(params.value().at("name"), "hello world");
}

TEST(QueryStringTest, AcceptsEmptyQueryAndEmptyValues) {
  auto empty = ParseQueryString("");
  ASSERT_TRUE(empty.ok());
  EXPECT_TRUE(empty.value().empty());

  auto value = ParseQueryString("cursor=");
  ASSERT_TRUE(value.ok());
  EXPECT_EQ(value.value().at("cursor"), "");
}

TEST(QueryStringTest, RejectsDuplicateEmptyAndMalformed) {
  EXPECT_FALSE(ParseQueryString("a=1&a=2").ok());
  EXPECT_FALSE(ParseQueryString("=1").ok());
  EXPECT_FALSE(ParseQueryString("a=%2").ok());
  EXPECT_FALSE(ParseQueryString("a=%zz").ok());
}

}  // namespace
}  // namespace imagenote
