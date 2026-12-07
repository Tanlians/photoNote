#include "modules/media/infrastructure/local_media_storage.h"

#include <string>
#include <utility>

#include "platform/storage/object_storage_sync.h"

namespace imagenote {
namespace media {

LocalMediaStorage::LocalMediaStorage(IObjectStorage& storage) : storage_(storage) {
}

Result<StoredObject> LocalMediaStorage::Put(const ObjectKey& key, std::string bytes) {
  return PutObjectAndWait(storage_, key, std::move(bytes));
}

Status LocalMediaStorage::Delete(const ObjectKey& key) {
  return DeleteObjectAndWait(storage_, key);
}

std::string LocalMediaStorage::PublicUrl(const ObjectKey& key) const {
  return storage_.PublicUrl(key);
}

}  // namespace media
}  // namespace imagenote
