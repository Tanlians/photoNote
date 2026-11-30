#include "shared/result.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "shared/error.h"
#include "shared/logging.h"
#include "shared/ports/cache.h"
#include "shared/ports/clock.h"
#include "shared/ports/object_storage.h"
#include "shared/ports/random.h"
#include "shared/request_context.h"

namespace imagenote {
namespace {

TEST(ResultTest, OkExposesValue) {
  const Result<int> result = Result<int>::Ok(42);
  EXPECT_TRUE(result.ok());
  EXPECT_EQ(result.value(), 42);
}

TEST(ResultTest, ErrExposesErrorFields) {
  Error error;
  error.code = ErrorCode::kNotFound;
  error.message = "not found";
  error.detail = "row 7 is missing";
  error.request_id = "req-123";

  const Result<int> result = Result<int>::Err(error);
  EXPECT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kNotFound);
  EXPECT_EQ(result.error().message, "not found");
  EXPECT_EQ(result.error().detail, "row 7 is missing");
  EXPECT_EQ(result.error().request_id, "req-123");
}

TEST(ResultTest, ErrorDefaultsToInternalAndEmptyStrings) {
  const Error error;
  EXPECT_EQ(error.code, ErrorCode::kInternal);
  EXPECT_TRUE(error.message.empty());
  EXPECT_TRUE(error.detail.empty());
  EXPECT_TRUE(error.request_id.empty());
}

TEST(ResultTest, SupportsMoveOnlyValues) {
  auto result = Result<std::unique_ptr<int>>::Ok(std::make_unique<int>(7));
  ASSERT_TRUE(result.ok());
  const std::unique_ptr<int>& held = result.value();
  ASSERT_NE(held, nullptr);
  EXPECT_EQ(*held, 7);

  std::unique_ptr<int> moved = std::move(result).value();
  ASSERT_NE(moved, nullptr);
  EXPECT_EQ(*moved, 7);
}

TEST(ResultTest, ErrorPathDoesNotThrow) {
  const Result<std::string> result = Result<std::string>::Err(
      Error{ErrorCode::kUnavailable, "service unavailable", "redis down", {}});
  EXPECT_NO_THROW({
    EXPECT_FALSE(result.ok());
    EXPECT_EQ(result.error().code, ErrorCode::kUnavailable);
  });
}

TEST(StatusTest, DefaultConstructsToOk) {
  const Status status;
  EXPECT_TRUE(status.ok());
}

TEST(StatusTest, StaticOkAndErr) {
  const Status ok = Status::Ok();
  EXPECT_TRUE(ok.ok());

  const Status err =
      Status::Err(Error{ErrorCode::kPermissionDenied, "permission denied", "", "req-9"});
  EXPECT_FALSE(err.ok());
  EXPECT_EQ(err.error().code, ErrorCode::kPermissionDenied);
  EXPECT_EQ(err.error().message, "permission denied");
  EXPECT_EQ(err.error().request_id, "req-9");
}

TEST(StatusTest, ErrorPathDoesNotThrow) {
  const Status status = Status::Err(Error{ErrorCode::kConflict, "conflict", "", ""});
  EXPECT_NO_THROW({
    EXPECT_FALSE(status.ok());
    EXPECT_EQ(status.error().code, ErrorCode::kConflict);
  });
}

TEST(SharedContractTest, PortsAreAbstractAndDefaultsAreSafe) {
  static_assert(std::has_virtual_destructor<ILogger>::value,
                "ILogger must have a virtual destructor");
  static_assert(std::is_abstract<IClock>::value, "IClock must be an interface");
  static_assert(std::is_abstract<IRandom>::value, "IRandom must be an interface");
  static_assert(std::is_abstract<ICache>::value, "ICache must be an interface");
  static_assert(std::is_abstract<IObjectStorage>::value, "IObjectStorage must be an interface");

  const RequestContext context;
  EXPECT_TRUE(context.request_id.empty());
  EXPECT_FALSE(context.user_id.has_value());
  EXPECT_TRUE(context.client_ip.empty());

  const StoredObject stored;
  EXPECT_TRUE(stored.key.empty());
  EXPECT_TRUE(stored.url.empty());
  EXPECT_EQ(stored.size, 0u);
}

}  // namespace
}  // namespace imagenote
