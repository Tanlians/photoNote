#ifndef IMAGENOTE_DELIVERY_HTTP_GATEWAY_CORE_H_
#define IMAGENOTE_DELIVERY_HTTP_GATEWAY_CORE_H_

#include "delivery/http/http_request.h"
#include "delivery/http/router.h"
#include "shared/logging.h"
#include "shared/observability/request_id.h"
#include "shared/ports/clock.h"

namespace imagenote {

// Transport-neutral HTTP request processing: request id, routing, error
// mapping, access logging. The brpc adapter (GatewayService) is a thin
// translation layer around this class.
class GatewayCore {
 public:
  GatewayCore(const Router& router, RequestIdGenerator& request_ids, ILogger& logger,
              IClock& clock);

  HttpResponse Handle(HttpRequestContext request);

 private:
  const Router& router_;
  RequestIdGenerator& request_ids_;
  ILogger& logger_;
  IClock& clock_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_GATEWAY_CORE_H_
