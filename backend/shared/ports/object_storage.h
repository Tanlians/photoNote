#ifndef IMAGENOTE_SHARED_PORTS_OBJECT_STORAGE_H_
#define IMAGENOTE_SHARED_PORTS_OBJECT_STORAGE_H_

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>

#include "shared/result.h"
#include "shared/types/object_key.h"

namespace imagenote {

struct StoredObject {
  std::string key;
  std::string url;
  uint64_t size = 0;
};

struct ObjectStat {
  uint64_t size = 0;
  std::chrono::system_clock::time_point modified_at;
};

// Asynchronous object storage port. Each callback is invoked exactly once,
// off the bthread worker thread. Implementations must bound their queues and
// report kResourceExhausted rather than blocking unboundedly.
class IObjectStorage {
 public:
  using PutCallback = std::function<void(Result<StoredObject>)>;
  using DeleteCallback = std::function<void(Status)>;
  using StatCallback = std::function<void(Result<ObjectStat>)>;

  virtual ~IObjectStorage() = default;

  virtual void Put(ObjectKey key, std::string bytes, PutCallback done) = 0;
  virtual void Delete(ObjectKey key, DeleteCallback done) = 0;
  virtual void Stat(ObjectKey key, StatCallback done) = 0;
  virtual std::string PublicUrl(const ObjectKey& key) const = 0;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_PORTS_OBJECT_STORAGE_H_
