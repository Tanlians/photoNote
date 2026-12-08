#include "delivery/http/gateway_service.h"

#include <brpc/closure_guard.h>
#include <brpc/controller.h>
#include <butil/endpoint.h>

#include <cctype>
#include <string>
#include <utility>

#include "delivery/http/client_ip.h"
#include "delivery/http/gateway_core.h"

namespace imagenote {
namespace {

HttpMethod MethodFromBrpc(brpc::HttpMethod method) {
  switch (method) {
    case brpc::HTTP_METHOD_DELETE:
      return HttpMethod::kDelete;
    case brpc::HTTP_METHOD_GET:
      return HttpMethod::kGet;
    case brpc::HTTP_METHOD_HEAD:
      return HttpMethod::kHead;
    case brpc::HTTP_METHOD_POST:
      return HttpMethod::kPost;
    case brpc::HTTP_METHOD_PUT:
      return HttpMethod::kPut;
    case brpc::HTTP_METHOD_PATCH:
      return HttpMethod::kPatch;
    case brpc::HTTP_METHOD_OPTIONS:
      return HttpMethod::kOptions;
    default:
      return HttpMethod::kGet;
  }
}

std::string Lowercase(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

}  // namespace

GatewayService::GatewayService(GatewayCore& core, std::string trusted_proxy_ip)
    : core_(core), trusted_proxy_ip_(std::move(trusted_proxy_ip)) {
}

void GatewayService::default_method(google::protobuf::RpcController* controller_base,
                                    const gateway::HttpRequest*, gateway::HttpResponse*,
                                    google::protobuf::Closure* done) {
  brpc::ClosureGuard done_guard(done);
  auto* controller = static_cast<brpc::Controller*>(controller_base);
  const brpc::HttpHeader& http_request = controller->http_request();

  HttpRequestContext request;
  request.method = MethodFromBrpc(http_request.method());
  request.path = http_request.uri().path();
  request.query = http_request.uri().query();
  request.body = controller->request_attachment().to_string();
  for (auto it = http_request.HeaderBegin(); it != http_request.HeaderEnd(); ++it) {
    request.headers[Lowercase(it->first)] = it->second;
  }
  // brpc stores Content-Type separately from the normal header map, so it is
  // not visited by HeaderBegin()/HeaderEnd().
  if (!http_request.content_type().empty()) {
    request.headers["content-type"] = http_request.content_type();
  }
  const std::string remote_ip = butil::ip2str(controller->remote_side().ip).c_str();
  request.client_ip = ResolveClientIp(remote_ip, request.headers, trusted_proxy_ip_);

  const HttpResponse response = core_.Handle(std::move(request));

  controller->http_response().set_status_code(response.status);
  for (const auto& header : response.headers) {
    controller->http_response().SetHeader(header.first, header.second);
  }
  controller->response_attachment().append(response.body);
}

}  // namespace imagenote
