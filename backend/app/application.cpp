#include "app/application.h"

#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "app/maintenance.h"
#include "app/server_config.h"
#include "delivery/http/gateway_core.h"
#include "delivery/http/gateway_service.h"
#include "delivery/http/handlers/health_handler.h"
#include "delivery/http/router.h"
#include "modules/identity/application/authenticate_session.h"
#include "modules/identity/application/cleanup_expired_sessions.h"
#include "modules/identity/application/get_current_user.h"
#include "modules/identity/application/get_user.h"
#include "modules/identity/application/login_user.h"
#include "modules/identity/application/logout_user.h"
#include "modules/identity/application/register_user.h"
#include "modules/identity/application/update_profile.h"
#include "modules/identity/delivery/http/auth_middleware.h"
#include "modules/identity/delivery/http/identity_handlers.h"
#include "modules/identity/infrastructure/cache_login_rate_limiter.h"
#include "modules/identity/infrastructure/mysql_session_repository.h"
#include "modules/identity/infrastructure/mysql_user_repository.h"
#include "modules/identity/infrastructure/openssl_password_hasher.h"
#include "modules/identity/infrastructure/secure_token_generator.h"
#include "modules/interaction/application/add_comment.h"
#include "modules/interaction/application/delete_comment.h"
#include "modules/interaction/application/get_interaction_summary.h"
#include "modules/interaction/application/get_like_state.h"
#include "modules/interaction/application/like_note.h"
#include "modules/interaction/application/list_comments.h"
#include "modules/interaction/application/unlike_note.h"
#include "modules/interaction/delivery/http/interaction_handlers.h"
#include "modules/interaction/infrastructure/mysql_comment_repository.h"
#include "modules/interaction/infrastructure/mysql_like_repository.h"
#include "modules/interaction/infrastructure/note_lookup_adapter.h"
#include "modules/media/application/cleanup_orphan_media.h"
#include "modules/media/application/delete_image.h"
#include "modules/media/application/get_image.h"
#include "modules/media/application/upload_image.h"
#include "modules/media/delivery/http/media_handlers.h"
#include "modules/media/infrastructure/local_media_storage.h"
#include "modules/media/infrastructure/mysql_media_repository.h"
#include "modules/media/infrastructure/openssl_content_hasher.h"
#include "modules/note/application/create_note.h"
#include "modules/note/application/delete_note.h"
#include "modules/note/application/get_note.h"
#include "modules/note/application/get_note_reference.h"
#include "modules/note/application/list_notes.h"
#include "modules/note/application/list_rankings.h"
#include "modules/note/application/list_user_notes.h"
#include "modules/note/application/update_note.h"
#include "modules/note/delivery/http/note_handlers.h"
#include "modules/note/infrastructure/media_lookup_adapter.h"
#include "modules/note/infrastructure/mysql_note_media_reference_checker.h"
#include "modules/note/infrastructure/mysql_note_repository.h"
#include "platform/executor/task_executor.h"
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

Application::Application(const AppConfig& config, const identity::IdentityConfig& identity_config,
                         ILogger& logger)
    : config_(config), identity_config_(identity_config), logger_(logger), request_ids_(random_) {
}

Application::~Application() {
  Stop();
}

Result<std::unique_ptr<Application>> Application::Create(
    const AppConfig& config, const identity::IdentityConfig& identity_config, ILogger& logger) {
  auto app = std::unique_ptr<Application>(new Application(config, identity_config, logger));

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

  app->user_repository_ = std::make_unique<identity::MySqlUserRepository>(*app->mysql_);
  app->session_repository_ = std::make_unique<identity::MySqlSessionRepository>(*app->mysql_);
  app->login_rate_limiter_ = std::make_unique<identity::CacheLoginRateLimiter>(
      *app->redis_, identity_config.login_max_attempts, identity_config.login_window);
  app->hash_executor_ = std::make_unique<TaskExecutor>(identity_config.hash_workers,
                                                       identity_config.hash_queue_capacity);
  app->password_hasher_ = std::make_unique<identity::OpenSslPasswordHasher>(
      *app->hash_executor_, app->random_, identity_config.password_hash_iterations);
  app->token_generator_ =
      std::make_unique<identity::SecureTokenGenerator>(app->random_, identity_config.token_bytes);
  app->register_user_ = std::make_unique<identity::RegisterUser>(
      *app->user_repository_, *app->password_hasher_, app->clock_);
  app->login_user_ = std::make_unique<identity::LoginUser>(
      *app->user_repository_, *app->session_repository_, *app->password_hasher_,
      *app->token_generator_, app->clock_, identity_config.session_ttl, *app->login_rate_limiter_);
  app->logout_user_ =
      std::make_unique<identity::LogoutUser>(*app->session_repository_, app->clock_);
  app->get_current_user_ = std::make_unique<identity::GetCurrentUser>(*app->user_repository_);
  app->get_user_ = std::make_unique<identity::GetUser>(*app->user_repository_);
  app->update_profile_ =
      std::make_unique<identity::UpdateProfile>(*app->user_repository_, app->clock_);
  app->authenticate_session_ = std::make_unique<identity::AuthenticateSession>(
      *app->session_repository_, *app->token_generator_, app->clock_);
  app->cleanup_expired_sessions_ =
      std::make_unique<identity::CleanupExpiredSessions>(*app->session_repository_, app->clock_);
  app->identity_handlers_ = std::make_unique<identity::IdentityHandlers>(
      *app->register_user_, *app->login_user_, *app->logout_user_, *app->get_current_user_,
      *app->get_user_, *app->update_profile_);

  app->media_repository_ = std::make_unique<media::MySqlMediaRepository>(*app->mysql_);
  app->media_storage_ = std::make_unique<media::LocalMediaStorage>(*app->storage_);
  app->content_hasher_ = std::make_unique<media::OpenSslContentHasher>();
  app->upload_image_ = std::make_unique<media::UploadImage>(
      *app->media_repository_, *app->media_storage_, *app->content_hasher_, app->random_,
      app->clock_, config.storage.max_object_bytes);
  app->get_image_ =
      std::make_unique<media::GetImage>(*app->media_repository_, *app->media_storage_);
  app->get_media_reference_ = std::make_unique<media::GetMediaReference>(*app->media_repository_);

  app->note_repository_ = std::make_unique<note::MySqlNoteRepository>(*app->mysql_);
  app->note_reference_checker_ =
      std::make_unique<note::MySqlNoteMediaReferenceChecker>(*app->mysql_);
  app->note_media_lookup_ = std::make_unique<note::MediaLookupAdapter>(*app->get_media_reference_);
  app->get_note_reference_ = std::make_unique<note::GetNoteReference>(*app->note_repository_);
  app->create_note_ = std::make_unique<note::CreateNote>(*app->note_repository_,
                                                         *app->note_media_lookup_, app->clock_);
  app->update_note_ = std::make_unique<note::UpdateNote>(*app->note_repository_,
                                                         *app->note_media_lookup_, app->clock_);
  app->delete_note_ = std::make_unique<note::DeleteNote>(*app->note_repository_);
  app->get_note_ = std::make_unique<note::GetNote>(*app->note_repository_);
  app->list_notes_ = std::make_unique<note::ListNotes>(*app->note_repository_);
  app->list_user_notes_ = std::make_unique<note::ListUserNotes>(*app->note_repository_);
  app->list_rankings_ = std::make_unique<note::ListRankings>(*app->note_repository_);
  app->note_handlers_ = std::make_unique<note::NoteHandlers>(
      *app->create_note_, *app->update_note_, *app->delete_note_, *app->get_note_,
      *app->list_notes_, *app->list_user_notes_, *app->list_rankings_);

  app->comment_repository_ = std::make_unique<interaction::MySqlCommentRepository>(*app->mysql_);
  app->like_repository_ = std::make_unique<interaction::MySqlLikeRepository>(*app->mysql_);
  app->interaction_note_lookup_ =
      std::make_unique<interaction::NoteLookupAdapter>(*app->get_note_reference_);
  app->add_comment_ = std::make_unique<interaction::AddComment>(
      *app->comment_repository_, *app->interaction_note_lookup_, app->clock_);
  app->list_comments_ = std::make_unique<interaction::ListComments>(*app->comment_repository_,
                                                                    *app->interaction_note_lookup_);
  app->delete_comment_ = std::make_unique<interaction::DeleteComment>(*app->comment_repository_);
  app->like_note_ = std::make_unique<interaction::LikeNote>(
      *app->like_repository_, *app->interaction_note_lookup_, app->clock_);
  app->unlike_note_ = std::make_unique<interaction::UnlikeNote>(*app->like_repository_,
                                                                *app->interaction_note_lookup_);
  app->get_interaction_summary_ = std::make_unique<interaction::GetInteractionSummary>(
      *app->comment_repository_, *app->like_repository_, *app->interaction_note_lookup_);
  app->get_like_state_ = std::make_unique<interaction::GetLikeState>(
      *app->like_repository_, *app->interaction_note_lookup_);
  app->interaction_handlers_ = std::make_unique<interaction::InteractionHandlers>(
      *app->add_comment_, *app->list_comments_, *app->delete_comment_, *app->like_note_,
      *app->unlike_note_, *app->get_interaction_summary_, *app->get_like_state_);

  app->delete_image_ = std::make_unique<media::DeleteImage>(
      *app->media_repository_, *app->media_storage_, *app->note_reference_checker_, app->clock_);
  app->cleanup_orphan_media_ = std::make_unique<media::CleanupOrphanMedia>(
      *app->media_repository_, *app->media_storage_, app->clock_,
      std::chrono::seconds(config.maintenance.orphan_media_age_seconds),
      config.maintenance.batch_size);
  app->media_handlers_ = std::make_unique<media::MediaHandlers>(
      *app->upload_image_, *app->get_image_, *app->delete_image_);

  app->maintenance_ = std::make_unique<MaintenanceService>(
      *app->cleanup_expired_sessions_, *app->cleanup_orphan_media_, app->logger_,
      std::chrono::seconds(config.maintenance.interval_seconds));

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

  router_->Add(HttpMethod::kPost, "/api/v1/user/register",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return identity_handlers_->Register(request, response);
               });
  router_->Add(HttpMethod::kPost, "/api/v1/user/login",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return identity_handlers_->Login(request, response);
               });
  router_->Add(
      HttpMethod::kPost, "/api/v1/user/logout",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return identity_handlers_->Logout(request, response);
      },
      RouteOptions{true});
  router_->Add(
      HttpMethod::kGet, "/api/v1/user/me",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return identity_handlers_->Me(request, response);
      },
      RouteOptions{true});
  router_->Add(HttpMethod::kGet, "/api/v1/users/:user_id",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return identity_handlers_->GetUserById(request, response);
               });
  router_->Add(
      HttpMethod::kPatch, "/api/v1/user/profile",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return identity_handlers_->UpdateUserProfile(request, response);
      },
      RouteOptions{true});

  router_->Add(
      HttpMethod::kPost, "/api/v1/images/upload",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return media_handlers_->Upload(request, response);
      },
      RouteOptions{true});
  router_->Add(HttpMethod::kGet, "/api/v1/images/:media_id",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return media_handlers_->Get(request, response);
               });
  router_->Add(
      HttpMethod::kDelete, "/api/v1/images/:media_id",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return media_handlers_->Delete(request, response);
      },
      RouteOptions{true});

  router_->Add(
      HttpMethod::kPost, "/api/v1/notes",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return note_handlers_->Create(request, response);
      },
      RouteOptions{true});
  router_->Add(HttpMethod::kGet, "/api/v1/notes",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return note_handlers_->List(request, response);
               });
  router_->Add(HttpMethod::kGet, "/api/v1/rankings",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return note_handlers_->Rankings(request, response);
               });
  router_->Add(HttpMethod::kGet, "/api/v1/notes/:note_id",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return note_handlers_->Get(request, response);
               });
  router_->Add(
      HttpMethod::kPatch, "/api/v1/notes/:note_id",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return note_handlers_->Update(request, response);
      },
      RouteOptions{true});
  router_->Add(
      HttpMethod::kDelete, "/api/v1/notes/:note_id",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return note_handlers_->Delete(request, response);
      },
      RouteOptions{true});
  router_->Add(HttpMethod::kGet, "/api/v1/users/:user_id/notes",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return note_handlers_->ListUser(request, response);
               });

  router_->Add(HttpMethod::kGet, "/api/v1/notes/:note_id/comments",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return interaction_handlers_->List(request, response);
               });
  router_->Add(
      HttpMethod::kPost, "/api/v1/notes/:note_id/comments",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return interaction_handlers_->Add(request, response);
      },
      RouteOptions{true});
  router_->Add(
      HttpMethod::kDelete, "/api/v1/comments/:comment_id",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return interaction_handlers_->Remove(request, response);
      },
      RouteOptions{true});
  router_->Add(HttpMethod::kGet, "/api/v1/notes/:note_id/interactions",
               [this](const HttpRequestContext& request, HttpResponse& response) {
                 return interaction_handlers_->Summary(request, response);
               });
  router_->Add(
      HttpMethod::kGet, "/api/v1/notes/:note_id/like",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return interaction_handlers_->LikeState(request, response);
      },
      RouteOptions{true});
  router_->Add(
      HttpMethod::kPut, "/api/v1/notes/:note_id/like",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return interaction_handlers_->Like(request, response);
      },
      RouteOptions{true});
  router_->Add(
      HttpMethod::kDelete, "/api/v1/notes/:note_id/like",
      [this](const HttpRequestContext& request, HttpResponse& response) {
        return interaction_handlers_->Unlike(request, response);
      },
      RouteOptions{true});

  AuthMiddleware auth_middleware = identity::MakeAuthMiddleware(*authenticate_session_);
  gateway_core_ = std::make_unique<GatewayCore>(*router_, request_ids_, logger_, clock_,
                                                std::move(auth_middleware));
  gateway_service_ = new GatewayService(*gateway_core_, config_.server.trusted_proxy_ip);

  brpc::ServerOptions options;
  ConfigureServerOptions(config_.server, gateway_service_, &options);
  if (server_.Start(config_.server.port, &options) != 0) {
    return Status::Err(
        AppError(ErrorCode::kUnavailable, "server start failed", "brpc listen failed"));
  }
  started_ = true;
  if (maintenance_) {
    maintenance_->Start();
  }
  return Status::Ok();
}

void Application::Stop() {
  if (maintenance_) {
    maintenance_->Stop();
  }
  if (started_) {
    server_.Stop(0);
    server_.Join();
    started_ = false;
  }
  if (hash_executor_) {
    hash_executor_->Shutdown();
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
