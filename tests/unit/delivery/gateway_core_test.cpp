#include "delivery/http/gateway_core.h"

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>
#include <string>
#include <utility>

#include "delivery/http/http_request.h"
#include "delivery/http/router.h"
#include "shared/error.h"
#include "shared/observability/request_id.h"
#include "shared/result.h"
#include "support/fake_clock.h"
#include "support/fake_logger.h"
#include "support/fake_random.h"

namespace imagenote {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

TimePoint FixedTime() {
  return TimePoint{std::chrono::milliseconds{1796032800123LL}};
}

Handler FixedHandler(std::string body, int status = 200) {
  return [body = std::move(body), status](const HttpRequestContext&, HttpResponse& response) {
    response.status = status;
    response.body = body;
    return Status::Ok();
  };
}

std::string FieldValue(const FakeLogger::Entry& entry, std::string_view key) {
  for (const LogField& field : entry.fields) {
    if (field.key == key) {
      return field.value;
    }
  }
  return {};
}

class GatewayCoreTest : public ::testing::Test {
 protected:
  GatewayCoreTest()
      : random_(),
        request_ids_(random_),
        clock_(FixedTime()),
        logger_(),
        router_(),
        core_(router_, request_ids_, logger_, clock_) {
  }

  void AddRoutes() {
    router_.Add(HttpMethod::kGet, "/hello", FixedHandler("{\"ok\":true}"));
    router_.Add(HttpMethod::kPost, "/only-post", FixedHandler("{\"ok\":true}"));
    router_.Add(HttpMethod::kGet, "/fail", [](const HttpRequestContext&, HttpResponse&) {
      return Status::Err(Error{ErrorCode::kNotFound, "missing", "sensitive detail", ""});
    });
    router_.Add(HttpMethod::kGet, "/boom", [](const HttpRequestContext&, HttpResponse&) -> Status {
      throw std::runtime_error("boom");
    });
  }

  FakeRandom random_;
  RequestIdGenerator request_ids_;
  FakeClock clock_;
  FakeLogger logger_;
  Router router_;
  GatewayCore core_;
};

TEST_F(GatewayCoreTest, HandlesFoundRouteAndSetsCommonHeaders) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/hello";

  const HttpResponse response = core_.Handle(request);
  EXPECT_EQ(response.status, 200);
  EXPECT_EQ(response.body, "{\"ok\":true}");
  EXPECT_EQ(response.headers.at("content-type"), "application/json; charset=utf-8");
  EXPECT_EQ(response.headers.at("cache-control"), "no-store");
  EXPECT_EQ(response.headers.at("x-content-type-options"), "nosniff");
  EXPECT_EQ(response.headers.at("x-request-id").size(), 32u);
}

TEST_F(GatewayCoreTest, ReusesValidInboundRequestId) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/hello";
  request.headers["x-request-id"] = "client-request-id";

  const HttpResponse response = core_.Handle(request);
  EXPECT_EQ(response.headers.at("x-request-id"), "client-request-id");
}

TEST_F(GatewayCoreTest, ReplacesInvalidInboundRequestId) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/hello";
  request.headers["x-request-id"] = "not valid";

  const HttpResponse response = core_.Handle(request);
  EXPECT_NE(response.headers.at("x-request-id"), "not valid");
  EXPECT_EQ(response.headers.at("x-request-id").size(), 32u);
}

TEST_F(GatewayCoreTest, Returns404JsonForUnknownPath) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/missing";

  const HttpResponse response = core_.Handle(request);
  EXPECT_EQ(response.status, 404);
  EXPECT_NE(response.body.find("\"code\":1004"), std::string::npos);
  EXPECT_NE(response.body.find("\"message\":\"not found\""), std::string::npos);
}

TEST_F(GatewayCoreTest, Returns405WithAllowHeader) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/only-post";

  const HttpResponse response = core_.Handle(request);
  EXPECT_EQ(response.status, 405);
  EXPECT_EQ(response.headers.at("allow"), "POST");
  EXPECT_NE(response.body.find("\"code\":1001"), std::string::npos);
}

TEST_F(GatewayCoreTest, MapsHandlerErrorWithoutLeakingDetail) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/fail";

  const HttpResponse response = core_.Handle(request);
  EXPECT_EQ(response.status, 404);
  EXPECT_NE(response.body.find("\"code\":1004"), std::string::npos);
  EXPECT_EQ(response.body.find("sensitive detail"), std::string::npos);
}

TEST_F(GatewayCoreTest, CatchesHandlerExceptionAndLogsOnlyDetail) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/boom";

  const HttpResponse response = core_.Handle(request);
  EXPECT_EQ(response.status, 500);
  EXPECT_NE(response.body.find("\"code\":1009"), std::string::npos);
  EXPECT_EQ(response.body.find("boom"), std::string::npos);

  const auto entries = logger_.Entries();
  bool found_exception = false;
  for (const auto& entry : entries) {
    if (entry.event == "handler_exception") {
      found_exception = true;
      EXPECT_EQ(FieldValue(entry, "detail"), "boom");
    }
  }
  EXPECT_TRUE(found_exception);
}

TEST_F(GatewayCoreTest, AccessLogHasNoQueryString) {
  AddRoutes();
  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/hello";
  request.query = "token=secret";

  core_.Handle(request);
  const auto entries = logger_.Entries();
  bool found = false;
  for (const auto& entry : entries) {
    if (entry.event != "http_request") {
      continue;
    }
    found = true;
    EXPECT_EQ(FieldValue(entry, "path"), "/hello");
    EXPECT_EQ(FieldValue(entry, "method"), "GET");
    EXPECT_EQ(FieldValue(entry, "status"), "200");
    EXPECT_TRUE(FieldValue(entry, "query").empty());
  }
  EXPECT_TRUE(found);
}

TEST_F(GatewayCoreTest, PassesPathParametersToHandler) {
  router_.Add(HttpMethod::kGet, "/users/:user_id",
              [](const HttpRequestContext& request, HttpResponse& response) {
                response.status = 200;
                response.body = request.path_params.at("user_id");
                return Status::Ok();
              });

  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/users/42";
  const HttpResponse response = core_.Handle(request);

  EXPECT_EQ(response.status, 200);
  EXPECT_EQ(response.body, "42");
}

TEST_F(GatewayCoreTest, RunsAuthMiddlewareBeforeProtectedHandler) {
  bool handler_called = false;
  router_.Add(
      HttpMethod::kGet, "/private",
      [&handler_called](const HttpRequestContext& request, HttpResponse& response) {
        handler_called = true;
        response.status = 200;
        response.body = std::to_string(request.user_id.value_or(0)) + ":" +
                        std::to_string(request.session_id.value_or(0));
        return Status::Ok();
      },
      RouteOptions{true});

  GatewayCore auth_core(router_, request_ids_, logger_, clock_, [](HttpRequestContext& request) {
    request.user_id = 7;
    request.session_id = 9;
    return Status::Ok();
  });

  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/private";
  const HttpResponse response = auth_core.Handle(request);

  EXPECT_TRUE(handler_called);
  EXPECT_EQ(response.status, 200);
  EXPECT_EQ(response.body, "7:9");
}

TEST_F(GatewayCoreTest, AuthFailureShortCircuitsProtectedHandler) {
  bool handler_called = false;
  router_.Add(
      HttpMethod::kGet, "/private",
      [&handler_called](const HttpRequestContext&, HttpResponse&) {
        handler_called = true;
        return Status::Ok();
      },
      RouteOptions{true});

  GatewayCore auth_core(router_, request_ids_, logger_, clock_, [](HttpRequestContext&) {
    return Status::Err(Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""});
  });

  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/private";
  const HttpResponse response = auth_core.Handle(request);

  EXPECT_FALSE(handler_called);
  EXPECT_EQ(response.status, 401);
  EXPECT_NE(response.body.find("\"code\":1002"), std::string::npos);
}

TEST_F(GatewayCoreTest, MissingAuthMiddlewareFailsClosed) {
  bool handler_called = false;
  router_.Add(
      HttpMethod::kGet, "/private",
      [&handler_called](const HttpRequestContext&, HttpResponse&) {
        handler_called = true;
        return Status::Ok();
      },
      RouteOptions{true});

  HttpRequestContext request;
  request.method = HttpMethod::kGet;
  request.path = "/private";
  const HttpResponse response = core_.Handle(request);

  EXPECT_FALSE(handler_called);
  EXPECT_EQ(response.status, 500);
}

}  // namespace
}  // namespace imagenote
