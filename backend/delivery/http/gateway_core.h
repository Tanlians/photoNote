#ifndef IMAGENOTE_DELIVERY_HTTP_GATEWAY_CORE_H_
#define IMAGENOTE_DELIVERY_HTTP_GATEWAY_CORE_H_

#include <functional>

#include "delivery/http/http_request.h"
#include "delivery/http/router.h"
#include "shared/logging.h"
#include "shared/observability/request_id.h"
#include "shared/ports/clock.h"

namespace imagenote {

// Authenticates a request before a route marked requires_auth is dispatched.
// Implementations may fill user_id/session_id. A non-ok Status short-circuits
// the request with the corresponding HTTP error.
using AuthMiddleware = std::function<Status(HttpRequestContext&)>;

// Transport-neutral HTTP request processing: request id, routing, auth,
// error mapping, access logging. The brpc adapter (GatewayService) is a thin
// translation layer around this class.
class GatewayCore {
 public:
  GatewayCore(const Router& router, RequestIdGenerator& request_ids, ILogger& logger, IClock& clock,
              AuthMiddleware auth_middleware = {});

  HttpResponse Handle(HttpRequestContext request);

 private:
  const Router& router_;
  RequestIdGenerator& request_ids_;
  ILogger& logger_;
  IClock& clock_;
  AuthMiddleware auth_middleware_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_GATEWAY_CORE_H_
