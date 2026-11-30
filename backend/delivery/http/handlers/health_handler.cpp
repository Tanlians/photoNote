#include "delivery/http/handlers/health_handler.h"

#include <string>
#include <utility>

#include "delivery/http/json_object.h"
#include "delivery/http/json_response.h"
#include "shared/error.h"

namespace imagenote {

HealthHandler::HealthHandler(std::vector<ReadinessProbe> probes, std::string version)
    : probes_(std::move(probes)), version_(std::move(version)) {
}

Status HealthHandler::Live(const HttpRequestContext& context, HttpResponse& response) const {
  JsonObject data;
  data.AddString("status", "ok");
  data.AddString("version", version_);
  response.status = 200;
  response.body = JsonResponse::Success(data, context.request_id);
  return Status::Ok();
}

Status HealthHandler::Ready(const HttpRequestContext& context, HttpResponse& response) const {
  JsonObject checks;
  bool all_ready = true;
  for (const ReadinessProbe& probe : probes_) {
    Status status = Status::Err(Error{ErrorCode::kInternal, "probe unavailable", "", ""});
    if (probe.check) {
      status = probe.check();
    }
    if (!status.ok()) {
      all_ready = false;
    }
    checks.AddString(probe.name, status.ok() ? "ok" : "unavailable");
  }

  JsonObject data;
  data.AddString("status", all_ready ? "ready" : "degraded");
  data.AddObject("checks", checks);
  response.status = all_ready ? 200 : 503;
  response.body = JsonResponse::Success(data, context.request_id);
  return Status::Ok();
}

}  // namespace imagenote
