#ifndef IMAGENOTE_PLATFORM_STORAGE_LOCAL_FILE_STORAGE_H_
#define IMAGENOTE_PLATFORM_STORAGE_LOCAL_FILE_STORAGE_H_

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

#include "platform/config/app_config.h"
#include "platform/executor/task_executor.h"
#include "platform/storage/file_system.h"
#include "shared/logging.h"
#include "shared/ports/object_storage.h"
#include "shared/ports/random.h"
#include "shared/result.h"

namespace imagenote {

class LocalFileStorage final : public IObjectStorage {
 public:
  static Result<std::unique_ptr<LocalFileStorage>> Create(const StorageConfig& config,
                                                          IFileSystem& fs, IRandom& random,
                                                          ILogger& logger);

  ~LocalFileStorage() override;

  LocalFileStorage(const LocalFileStorage&) = delete;
  LocalFileStorage& operator=(const LocalFileStorage&) = delete;

  void Put(ObjectKey key, std::string bytes, PutCallback done) override;
  void Delete(ObjectKey key, DeleteCallback done) override;
  void Stat(ObjectKey key, StatCallback done) override;
  std::string PublicUrl(const ObjectKey& key) const override;

  void Shutdown();

 private:
  LocalFileStorage(StorageConfig config, IFileSystem& fs, IRandom& random, ILogger& logger,
                   std::filesystem::path root, std::filesystem::path tmp_dir,
                   std::unique_ptr<TaskExecutor> executor);

  void DoPut(ObjectKey key, std::string bytes, PutCallback done);
  void DoDelete(ObjectKey key, DeleteCallback done);
  void DoStat(ObjectKey key, StatCallback done);

  StorageConfig config_;
  IFileSystem& fs_;
  IRandom& random_;
  ILogger& logger_;
  std::filesystem::path root_;
  std::filesystem::path tmp_dir_;
  std::string public_base_;
  std::unique_ptr<TaskExecutor> executor_;
  std::atomic<bool> stopped_{false};
  std::mutex random_mutex_;
};

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_STORAGE_LOCAL_FILE_STORAGE_H_
