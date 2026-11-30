#include "platform/mysql/mysql_error_mapper.h"

#include <gtest/gtest.h>

#include <string>

#include "shared/error.h"

namespace imagenote {
namespace {

TEST(MySqlErrorMapperTest, MapsDuplicateKeyToConflict) {
  const Error error = MapMySqlError(1062);
  EXPECT_EQ(error.code, ErrorCode::kConflict);
  EXPECT_NE(error.detail.find("1062"), std::string::npos);
}

TEST(MySqlErrorMapperTest, MapsConnectionAndLockErrorsToUnavailable) {
  for (const uint16_t code : {2006, 2013, 1205, 1213}) {
    const Error error = MapMySqlError(code);
    EXPECT_EQ(error.code, ErrorCode::kUnavailable) << code;
    EXPECT_NE(error.detail.find(std::to_string(code)), std::string::npos);
  }
}

TEST(MySqlErrorMapperTest, MapsAuthenticationFailureWithoutLeakingCredentials) {
  const Error error = MapMySqlError(1045);
  EXPECT_EQ(error.code, ErrorCode::kInternal);
  EXPECT_EQ(error.detail.find("password"), std::string::npos);
}

TEST(MySqlErrorMapperTest, UnknownCodeIsInternalAndSafe) {
  const Error error = MapMySqlError(9999);
  EXPECT_EQ(error.code, ErrorCode::kInternal);
  EXPECT_FALSE(error.message.empty());
  EXPECT_NE(error.detail.find("9999"), std::string::npos);
  EXPECT_EQ(error.message.find("SELECT"), std::string::npos);
}

}  // namespace
}  // namespace imagenote
