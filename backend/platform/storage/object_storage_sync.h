#ifndef IMAGENOTE_PLATFORM_STORAGE_OBJECT_STORAGE_SYNC_H_
#define IMAGENOTE_PLATFORM_STORAGE_OBJECT_STORAGE_SYNC_H_

#include <string>

#include "shared/ports/object_storage.h"
#include "shared/result.h"
#include "shared/types/object_key.h"

namespace imagenote {

// Bridges the asynchronous IObjectStorage port to synchronous application
// code. Implementations wait with bthread-aware synchronization, so a bthread
// yields its pthread instead of blocking a worker thread. The storage callback
// runs on the storage executor.
Result<StoredObject> PutObjectAndWait(IObjectStorage& storage, ObjectKey key, std::string bytes);
Status DeleteObjectAndWait(IObjectStorage& storage, ObjectKey key);
Result<ObjectStat> StatObjectAndWait(IObjectStorage& storage, const ObjectKey& key);

}  // namespace imagenote

#endif  // IMAGENOTE_PLATFORM_STORAGE_OBJECT_STORAGE_SYNC_H_
