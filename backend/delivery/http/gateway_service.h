#ifndef IMAGENOTE_DELIVERY_HTTP_GATEWAY_SERVICE_H_
#define IMAGENOTE_DELIVERY_HTTP_GATEWAY_SERVICE_H_

#include "http_gateway.pb.h"

namespace imagenote {

class GatewayCore;

// Thin brpc adapter: translates brpc's HTTP Controller into the transport-neutral
// GatewayCore and writes the response back. It contains no business logic.
class GatewayService final : public gateway::HttpGateway {
 public:
  explicit GatewayService(GatewayCore& core);

  void default_method(google::protobuf::RpcController* controller,
                      const gateway::HttpRequest* request, gateway::HttpResponse* response,
                      google::protobuf::Closure* done) override;

 private:
  GatewayCore& core_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_GATEWAY_SERVICE_H_
