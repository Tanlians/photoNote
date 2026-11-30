#include "app/application.h"

#include <string>
#include <utility>
#include <vector>

#include "app/server_config.h"
#include "delivery/http/gateway_core.h"
#include "delivery/http/gateway_service.h"
#include "delivery/http/handlers/health_handler.h"
#include "delivery/http/router.h"
#include "platform/mysql/mysql_client.h"
#include "platform/redis/redis_cache.h"
#include "platform/storage/local_file_storage.h"
#include "shared/error.h"

namespace imagenote {
namespace {

constexpr char kVersion[] = "0.1.0";

Error AppError(ErrorCode code, std::string message, std::string detail) {
  return Error{code, std::move(message), std::move(detail), ""};
}

}  // namespace

Application::Application(const AppConfig& config, ILogger& logger)
    : config_(config), logger_(logger), request_ids_(random_) {
}

Application::~Application() {
  Stop();
}

Result<std::unique_ptr<Application>> Application::Create(const AppConfig& config, ILogger& logger) {
  auto app = std::unique_ptr<Application>(new Application(config, logger));

  auto mysql = MySqlClient::Create(config.mysql, logger);
  if (!mysql.ok()) {
    return Result<std::unique_ptr<Application>>::Err(mysql.error());
  }
  app->mysql_ = std::move(mysql).value();

  auto redis = RedisCache::Create(config.redis, logger);
  if (!redis.ok()) {
    return Result<std::unique_ptr<Application>>::Err(redis.error());
  }
  app->redis_ = std::move(redis).value();

  auto storage = LocalFileStorage::Create(config.storage, app->fs_, app->random_, logger);
  if (!storage.ok()) {
    return Result<std::unique_ptr<Application>>::Err(storage.error());
  }
  app->storage_ = std::move(storage).value();

  return Result<std::unique_ptr<Application>>::Ok(std::move(app));
}

Status Application::Start() {
  if (started_) {
    return Status::Ok();
  }
  if (!mysql_ || !redis_ || !storage_) {
    return Status::Err(
        AppError(ErrorCode::kInternal, "application not initialized", "missing dependencies"));
  }

  std::vector<ReadinessProbe> probes;
  probes.push_back(ReadinessProbe{"mysql", [this]() { return mysql_->Ping(); }});
  probes.push_back(ReadinessProbe{"redis", [this]() { return redis_->Ping(); }});
  health_ = std::make_unique<HealthHandler>(std::move(probes), kVersion);

  router_ = std::make_unique<Router>();
  router_->Add(HttpMethod::kGet, "/healthz",
               [this](const HttpRequestContext& context, HttpResponse& response) {
                 return health_->Live(context, response);
               });
  router_->Add(HttpMethod::kGet, "/readyz",
               [this](const HttpRequestContext& context, HttpResponse& response) {
                 return health_->Ready(context, response);
               });

  gateway_core_ = std::make_unique<GatewayCore>(*router_, request_ids_, logger_, clock_);
  gateway_service_ = new GatewayService(*gateway_core_);

  brpc::ServerOptions options;
  ConfigureServerOptions(config_.server, gateway_service_, &options);
  if (server_.Start(config_.server.port, &options) != 0) {
    return Status::Err(
        AppError(ErrorCode::kUnavailable, "server start failed", "brpc listen failed"));
  }
  started_ = true;
  return Status::Ok();
}

void Application::Stop() {
  if (started_) {
    server_.Stop(0);
    server_.Join();
    started_ = false;
  }
  if (storage_) {
    storage_->Shutdown();
  }
}

int Application::Run() {
  if (!started_) {
    return 1;
  }
  server_.RunUntilAskedToQuit();
  return 0;
}

}  // namespace imagenote
