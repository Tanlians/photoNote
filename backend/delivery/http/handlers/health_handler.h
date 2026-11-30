#ifndef IMAGENOTE_DELIVERY_HTTP_HANDLERS_HEALTH_HANDLER_H_
#define IMAGENOTE_DELIVERY_HTTP_HANDLERS_HEALTH_HANDLER_H_

#include <functional>
#include <string>
#include <vector>

#include "delivery/http/http_request.h"
#include "shared/result.h"

namespace imagenote {

struct ReadinessProbe {
  std::string name;
  std::function<Status()> check;
};

class HealthHandler {
 public:
  HealthHandler(std::vector<ReadinessProbe> probes, std::string version);

  Status Live(const HttpRequestContext& context, HttpResponse& response) const;
  Status Ready(const HttpRequestContext& context, HttpResponse& response) const;

 private:
  std::vector<ReadinessProbe> probes_;
  std::string version_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_HANDLERS_HEALTH_HANDLER_H_
