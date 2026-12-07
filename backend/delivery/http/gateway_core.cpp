#include "delivery/http/gateway_core.h"

#include <chrono>
#include <exception>
#include <string>
#include <utility>

#include "delivery/http/http_status.h"
#include "delivery/http/json_response.h"
#include "shared/error.h"

namespace imagenote {
namespace {

HttpResponse MakeErrorResponse(const Error& error, std::string_view request_id) {
  HttpResponse response;
  response.status = HttpStatusFor(error.code);
  response.body = JsonResponse::Error(error, request_id);
  return response;
}

std::string JoinAllowed(const std::vector<HttpMethod>& allowed) {
  std::string result;
  for (const HttpMethod method : allowed) {
    if (!result.empty()) {
      result += ", ";
    }
    result += ToString(method);
  }
  return result;
}

Error RequestError(ErrorCode code, std::string message, std::string_view request_id) {
  return Error{code, std::move(message), "", std::string(request_id)};
}

}  // namespace

GatewayCore::GatewayCore(const Router& router, RequestIdGenerator& request_ids, ILogger& logger,
                         IClock& clock, AuthMiddleware auth_middleware)
    : router_(router),
      request_ids_(request_ids),
      logger_(logger),
      clock_(clock),
      auth_middleware_(std::move(auth_middleware)) {
}

HttpResponse GatewayCore::Handle(HttpRequestContext request) {
  const auto started_at = clock_.Now();

  const auto header = request.headers.find("x-request-id");
  if (header != request.headers.end() && RequestIdGenerator::IsValid(header->second)) {
    request.request_id = header->second;
  } else {
    request.request_id = request_ids_.Generate();
    if (request.request_id.empty()) {
      request.request_id = "unknown";
    }
  }

  HttpResponse response;
  try {
    const RouteMatch match = router_.Match(request.method, request.path);
    if (match.kind == RouteMatch::Kind::kFound) {
      request.path_params = match.params;
      Status status = Status::Ok();
      if (match.requires_auth) {
        if (!auth_middleware_) {
          status = Status::Err(
              RequestError(ErrorCode::kInternal, "authentication unavailable", request.request_id));
        } else {
          status = auth_middleware_(request);
        }
      }
      if (status.ok()) {
        status = match.handler(request, response);
      }
      if (!status.ok()) {
        response = MakeErrorResponse(status.error(), request.request_id);
      }
    } else if (match.kind == RouteMatch::Kind::kMethodNotAllowed) {
      response.status = 405;
      response.body = JsonResponse::Error(
          RequestError(ErrorCode::kInvalidArgument, "method not allowed", request.request_id),
          request.request_id);
      response.headers["allow"] = JoinAllowed(match.allowed);
    } else {
      response = MakeErrorResponse(
          RequestError(ErrorCode::kNotFound, "not found", request.request_id), request.request_id);
    }
  } catch (const std::exception& error) {
    logger_.Log(LogLevel::kError, "handler_exception",
                {{"request_id", request.request_id}, {"detail", error.what()}});
    response =
        MakeErrorResponse(RequestError(ErrorCode::kInternal, "internal error", request.request_id),
                          request.request_id);
  } catch (...) {
    logger_.Log(LogLevel::kError, "handler_exception",
                {{"request_id", request.request_id}, {"detail", "unknown exception"}});
    response =
        MakeErrorResponse(RequestError(ErrorCode::kInternal, "internal error", request.request_id),
                          request.request_id);
  }

  response.headers["content-type"] = "application/json; charset=utf-8";
  response.headers["cache-control"] = "no-store";
  response.headers["x-request-id"] = request.request_id;
  response.headers["x-content-type-options"] = "nosniff";

  const auto elapsed =
      std::chrono::duration_cast<std::chrono::milliseconds>(clock_.Now() - started_at);
  logger_.Log(LogLevel::kInfo, "http_request",
              {{"method", std::string(ToString(request.method))},
               {"path", request.path},
               {"status", std::to_string(response.status)},
               {"latency_ms", std::to_string(elapsed.count())},
               {"request_id", request.request_id},
               {"client_ip", request.client_ip}});

  return response;
}

}  // namespace imagenote
