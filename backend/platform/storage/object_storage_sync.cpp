#include "platform/storage/object_storage_sync.h"

#include <bthread/countdown_event.h>

#include <optional>
#include <string>
#include <utility>

#include "shared/error.h"

namespace imagenote {
namespace {

Error MissingCallbackResult(std::string detail) {
  return Error{ErrorCode::kInternal, "storage callback failed", std::move(detail), ""};
}

}  // namespace

Result<StoredObject> PutObjectAndWait(IObjectStorage& storage, ObjectKey key, std::string bytes) {
  bthread::CountdownEvent done(1);
  std::optional<Result<StoredObject>> result;
  storage.Put(std::move(key), std::move(bytes), [&result, &done](Result<StoredObject> value) {
    result = std::move(value);
    done.signal();
  });
  done.wait();
  if (!result.has_value()) {
    return Result<StoredObject>::Err(MissingCallbackResult("no callback result"));
  }
  return std::move(*result);
}

Status DeleteObjectAndWait(IObjectStorage& storage, ObjectKey key) {
  bthread::CountdownEvent done(1);
  std::optional<Status> result;
  storage.Delete(std::move(key), [&result, &done](Status value) {
    result = std::move(value);
    done.signal();
  });
  done.wait();
  if (!result.has_value()) {
    return Status::Err(MissingCallbackResult("no callback result"));
  }
  return std::move(*result);
}

Result<ObjectStat> StatObjectAndWait(IObjectStorage& storage, const ObjectKey& key) {
  bthread::CountdownEvent done(1);
  std::optional<Result<ObjectStat>> result;
  storage.Stat(key, [&result, &done](Result<ObjectStat> value) {
    result = std::move(value);
    done.signal();
  });
  done.wait();
  if (!result.has_value()) {
    return Result<ObjectStat>::Err(MissingCallbackResult("no callback result"));
  }
  return std::move(*result);
}

}  // namespace imagenote
