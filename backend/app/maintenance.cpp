#include "app/maintenance.h"

#include <chrono>
#include <exception>
#include <string>
#include <system_error>
#include <utility>

#include "modules/identity/application/cleanup_expired_sessions.h"
#include "modules/media/application/cleanup_orphan_media.h"
#include "shared/error.h"

namespace imagenote {
namespace {

std::string ErrorDetail(const Error& error) {
  if (error.detail.empty()) return error.message;
  return error.message + ": " + error.detail;
}

}  // namespace

MaintenanceService::MaintenanceService(identity::CleanupExpiredSessions& sessions,
                                       media::CleanupOrphanMedia& media, ILogger& logger,
                                       std::chrono::seconds interval)
    : sessions_(sessions), media_(media), logger_(logger), interval_(interval) {
}

MaintenanceService::~MaintenanceService() {
  Stop();
}

void MaintenanceService::Start() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (running_ || interval_.count() <= 0) {
    return;
  }
  stopping_ = false;
  running_ = true;
  try {
    thread_ = std::thread(&MaintenanceService::Loop, this);
  } catch (const std::system_error& error) {
    running_ = false;
    logger_.Log(LogLevel::kWarn, "maintenance_thread_start_failed", {{"detail", error.what()}});
  }
}

void MaintenanceService::Stop() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_) {
      return;
    }
    stopping_ = true;
  }
  wake_.notify_all();
  if (thread_.joinable()) {
    thread_.join();
  }
  {
    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
  }
}

void MaintenanceService::Loop() {
  RunOnce();

  std::unique_lock<std::mutex> lock(mutex_);
  while (!stopping_) {
    if (wake_.wait_for(lock, interval_, [this]() { return stopping_; })) {
      break;
    }
    lock.unlock();
    RunOnce();
    lock.lock();
  }
}

void MaintenanceService::RunOnce() {
  try {
    auto sessions = sessions_.Execute();
    if (sessions.ok()) {
      logger_.Log(LogLevel::kInfo, "maintenance_sessions",
                  {{"deleted", std::to_string(sessions.value())}});
    } else {
      logger_.Log(LogLevel::kWarn, "maintenance_sessions_failed",
                  {{"detail", ErrorDetail(sessions.error())}});
    }
  } catch (const std::exception& error) {
    logger_.Log(LogLevel::kWarn, "maintenance_sessions_failed", {{"detail", error.what()}});
  }

  try {
    auto media = media_.Execute();
    if (media.ok()) {
      logger_.Log(LogLevel::kInfo, "maintenance_media",
                  {{"scanned", std::to_string(media.value().scanned)},
                   {"deleted", std::to_string(media.value().deleted)},
                   {"failed", std::to_string(media.value().failed)}});
    } else {
      logger_.Log(LogLevel::kWarn, "maintenance_media_failed",
                  {{"detail", ErrorDetail(media.error())}});
    }
  } catch (const std::exception& error) {
    logger_.Log(LogLevel::kWarn, "maintenance_media_failed", {{"detail", error.what()}});
  }
}

}  // namespace imagenote
