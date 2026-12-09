#ifndef IMAGENOTE_APP_APPLICATION_H_
#define IMAGENOTE_APP_APPLICATION_H_

#include <brpc/server.h>

#include <memory>

#include "modules/identity/config/identity_config.h"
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
class MaintenanceService;
class MySqlClient;
class RedisCache;
class Router;
class TaskExecutor;

namespace identity {
class AuthenticateSession;
class CacheLoginRateLimiter;
class CleanupExpiredSessions;
class GetCurrentUser;
class GetUser;
class IdentityHandlers;
class LoginUser;
class LogoutUser;
class MySqlSessionRepository;
class MySqlUserRepository;
class OpenSslPasswordHasher;
class RegisterUser;
class SecureTokenGenerator;
class UpdateProfile;
}  // namespace identity

namespace media {
class CleanupOrphanMedia;
class DeleteImage;
class GetImage;
class GetMediaReference;
class LocalMediaStorage;
class MediaHandlers;
class MySqlMediaRepository;
class OpenSslContentHasher;
class UploadImage;
}  // namespace media

namespace note {
class CreateNote;
class DeleteNote;
class GetNote;
class GetNoteReference;
class ListNotes;
class ListRankings;
class ListUserNotes;
class MediaLookupAdapter;
class MySqlNoteMediaReferenceChecker;
class MySqlNoteRepository;
class NoteHandlers;
class UpdateNote;
}  // namespace note

namespace interaction {
class AddComment;
class DeleteComment;
class GetInteractionSummary;
class GetLikeState;
class InteractionHandlers;
class LikeNote;
class ListComments;
class MySqlCommentRepository;
class MySqlLikeRepository;
class NoteLookupAdapter;
class UnlikeNote;
}  // namespace interaction

// Composition root for the single server process. Owns infrastructure until
// the brpc Server (declared last) has been destroyed.
class Application {
 public:
  static Result<std::unique_ptr<Application>> Create(
      const AppConfig& config, const identity::IdentityConfig& identity_config, ILogger& logger);

  ~Application();

  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;

  Status Start();
  void Stop();
  int Run();

 private:
  Application(const AppConfig& config, const identity::IdentityConfig& identity_config,
              ILogger& logger);

  AppConfig config_;
  identity::IdentityConfig identity_config_;
  ILogger& logger_;
  SystemClock clock_;
  OpenSslRandom random_;
  RequestIdGenerator request_ids_;

  std::unique_ptr<MySqlClient> mysql_;
  std::unique_ptr<RedisCache> redis_;
  PosixFileSystem fs_;
  std::unique_ptr<LocalFileStorage> storage_;

  std::unique_ptr<identity::MySqlUserRepository> user_repository_;
  std::unique_ptr<identity::MySqlSessionRepository> session_repository_;
  std::unique_ptr<identity::CacheLoginRateLimiter> login_rate_limiter_;
  std::unique_ptr<TaskExecutor> hash_executor_;
  std::unique_ptr<identity::OpenSslPasswordHasher> password_hasher_;
  std::unique_ptr<identity::SecureTokenGenerator> token_generator_;
  std::unique_ptr<identity::RegisterUser> register_user_;
  std::unique_ptr<identity::LoginUser> login_user_;
  std::unique_ptr<identity::LogoutUser> logout_user_;
  std::unique_ptr<identity::GetCurrentUser> get_current_user_;
  std::unique_ptr<identity::GetUser> get_user_;
  std::unique_ptr<identity::UpdateProfile> update_profile_;
  std::unique_ptr<identity::AuthenticateSession> authenticate_session_;
  std::unique_ptr<identity::CleanupExpiredSessions> cleanup_expired_sessions_;
  std::unique_ptr<identity::IdentityHandlers> identity_handlers_;

  std::unique_ptr<media::MySqlMediaRepository> media_repository_;
  std::unique_ptr<media::LocalMediaStorage> media_storage_;
  std::unique_ptr<media::OpenSslContentHasher> content_hasher_;
  std::unique_ptr<media::UploadImage> upload_image_;
  std::unique_ptr<media::GetImage> get_image_;
  std::unique_ptr<media::GetMediaReference> get_media_reference_;

  std::unique_ptr<note::MySqlNoteRepository> note_repository_;
  std::unique_ptr<note::MySqlNoteMediaReferenceChecker> note_reference_checker_;
  std::unique_ptr<note::MediaLookupAdapter> note_media_lookup_;
  std::unique_ptr<note::GetNoteReference> get_note_reference_;
  std::unique_ptr<note::CreateNote> create_note_;
  std::unique_ptr<note::UpdateNote> update_note_;
  std::unique_ptr<note::DeleteNote> delete_note_;
  std::unique_ptr<note::GetNote> get_note_;
  std::unique_ptr<note::ListNotes> list_notes_;
  std::unique_ptr<note::ListUserNotes> list_user_notes_;
  std::unique_ptr<note::ListRankings> list_rankings_;
  std::unique_ptr<note::NoteHandlers> note_handlers_;

  std::unique_ptr<interaction::MySqlCommentRepository> comment_repository_;
  std::unique_ptr<interaction::MySqlLikeRepository> like_repository_;
  std::unique_ptr<interaction::NoteLookupAdapter> interaction_note_lookup_;
  std::unique_ptr<interaction::AddComment> add_comment_;
  std::unique_ptr<interaction::ListComments> list_comments_;
  std::unique_ptr<interaction::DeleteComment> delete_comment_;
  std::unique_ptr<interaction::LikeNote> like_note_;
  std::unique_ptr<interaction::UnlikeNote> unlike_note_;
  std::unique_ptr<interaction::GetInteractionSummary> get_interaction_summary_;
  std::unique_ptr<interaction::GetLikeState> get_like_state_;
  std::unique_ptr<interaction::InteractionHandlers> interaction_handlers_;

  std::unique_ptr<media::DeleteImage> delete_image_;
  std::unique_ptr<media::CleanupOrphanMedia> cleanup_orphan_media_;
  std::unique_ptr<media::MediaHandlers> media_handlers_;

  std::unique_ptr<MaintenanceService> maintenance_;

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
