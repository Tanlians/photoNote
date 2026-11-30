#ifndef IMAGENOTE_APP_APPLICATION_H_
#define IMAGENOTE_APP_APPLICATION_H_

#include <brpc/server.h>

#include <memory>

#include "platform/config/app_config.h"
#include "platform/crypto/openssl_random.h"
#include "platform/storage/posix_file_system.h"
#include "platform/time/system_clock.h"
#include "shared/logging.h"
#include "shared/observability/request_id.h"
#include "shared/result.h"

namespace imagenote {

class GatewayCore;
class GatewayService;
class HealthHandler;
class LocalFileStorage;
class MySqlClient;
class RedisCache;
class Router;

// Composition root for the single Phase 1 server process. Owns infrastructure
// until the brpc Server (declared last) has been destroyed.
class Application {
 public:
  static Result<std::unique_ptr<Application>> Create(const AppConfig& config, ILogger& logger);

  ~Application();

  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;

  Status Start();
  void Stop();
  int Run();

 private:
  explicit Application(const AppConfig& config, ILogger& logger);

  AppConfig config_;
  ILogger& logger_;
  SystemClock clock_;
  OpenSslRandom random_;
  RequestIdGenerator request_ids_;

  std::unique_ptr<MySqlClient> mysql_;
  std::unique_ptr<RedisCache> redis_;
  PosixFileSystem fs_;
  std::unique_ptr<LocalFileStorage> storage_;

  std::unique_ptr<HealthHandler> health_;
  std::unique_ptr<Router> router_;
  std::unique_ptr<GatewayCore> gateway_core_;
  GatewayService* gateway_service_ = nullptr;

  // Declared last so it is destroyed before the dependencies above. The server
  // owns gateway_service_.
  brpc::Server server_;
  bool started_ = false;
};

}  // namespace imagenote

#endif  // IMAGENOTE_APP_APPLICATION_H_
