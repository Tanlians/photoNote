#include "delivery/http/http_status.h"

#include <gtest/gtest.h>

#include "shared/error.h"

namespace imagenote {
namespace {

TEST(HttpStatusTest, MapsBusinessErrorsToHttpStatuses) {
  EXPECT_EQ(HttpStatusFor(ErrorCode::kOk), 200);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kInvalidArgument), 400);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kUnauthenticated), 401);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kPermissionDenied), 403);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kNotFound), 404);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kConflict), 409);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kRateLimited), 429);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kResourceExhausted), 503);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kUnavailable), 503);
  EXPECT_EQ(HttpStatusFor(ErrorCode::kInternal), 500);
}

TEST(HttpStatusTest, UnknownCodeFallsBackTo500) {
  EXPECT_EQ(HttpStatusFor(static_cast<ErrorCode>(99999)), 500);
}

}  // namespace
}  // namespace imagenote
