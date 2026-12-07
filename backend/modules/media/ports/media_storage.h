#ifndef IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_STORAGE_H_
#define IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_STORAGE_H_

#include <string>

#include "shared/ports/object_storage.h"
#include "shared/result.h"
#include "shared/types/object_key.h"

namespace imagenote {
namespace media {

// Synchronous storage port used by Media application code. The infrastructure
// adapter bridges to the async IObjectStorage without blocking a bthread.
class IMediaStorage {
 public:
  virtual ~IMediaStorage() = default;

  virtual Result<StoredObject> Put(const ObjectKey& key, std::string bytes) = 0;
  virtual Status Delete(const ObjectKey& key) = 0;
  virtual std::string PublicUrl(const ObjectKey& key) const = 0;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_MEDIA_PORTS_MEDIA_STORAGE_H_
