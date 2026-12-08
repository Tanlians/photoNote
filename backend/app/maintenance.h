#ifndef IMAGENOTE_APP_MAINTENANCE_H_
#define IMAGENOTE_APP_MAINTENANCE_H_

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "shared/logging.h"

namespace imagenote {

namespace identity {
class CleanupExpiredSessions;
}  // namespace identity

namespace media {
class CleanupOrphanMedia;
}  // namespace media

// Runs bounded maintenance use cases on a dedicated (non-bthread) thread.
// The first pass runs immediately after the server starts, then every interval.
class MaintenanceService {
 public:
  MaintenanceService(identity::CleanupExpiredSessions& sessions, media::CleanupOrphanMedia& media,
                     ILogger& logger, std::chrono::seconds interval);
  ~MaintenanceService();

  MaintenanceService(const MaintenanceService&) = delete;
  MaintenanceService& operator=(const MaintenanceService&) = delete;

  void Start();
  void Stop();

 private:
  void Loop();
  void RunOnce();

  identity::CleanupExpiredSessions& sessions_;
  media::CleanupOrphanMedia& media_;
  ILogger& logger_;
  std::chrono::seconds interval_;

  std::mutex mutex_;
  std::condition_variable wake_;
  std::thread thread_;
  bool stopping_ = false;
  bool running_ = false;
};

}  // namespace imagenote

#endif  // IMAGENOTE_APP_MAINTENANCE_H_
