#ifndef IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_LOCAL_MEDIA_STORAGE_H_
#define IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_LOCAL_MEDIA_STORAGE_H_

#include <string>

#include "modules/media/ports/media_storage.h"
#include "shared/ports/object_storage.h"
#include "shared/result.h"
#include "shared/types/object_key.h"

namespace imagenote {
namespace media {

// Bridges Media's synchronous storage port to the platform async object
// storage. The wait is bthread-aware; file I/O still runs on the storage
// executor.
class LocalMediaStorage final : public IMediaStorage {
 public:
  explicit LocalMediaStorage(IObjectStorage& storage);

  Result<StoredObject> Put(const ObjectKey& key, std::string bytes) override;
  Status Delete(const ObjectKey& key) override;
  std::string PublicUrl(const ObjectKey& key) const override;

 private:
  IObjectStorage& storage_;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_INFRASTRUCTURE_LOCAL_MEDIA_STORAGE_H_
