#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_STORAGE_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_STORAGE_H_

#include <map>
#include <string>
#include <utility>

#include "modules/media/ports/media_storage.h"
#include "shared/error.h"
#include "shared/result.h"
#include "shared/types/object_key.h"

namespace imagenote {
namespace media {

class FakeMediaStorage final : public IMediaStorage {
 public:
  Result<StoredObject> Put(const ObjectKey& key, std::string bytes) override {
    if (fail_put_) {
      return Result<StoredObject>::Err(StorageError());
    }
    objects_[key.value()] = std::move(bytes);
    return Result<StoredObject>::Ok(StoredObject{
        key.value(), PublicUrl(key), static_cast<std::uint64_t>(objects_[key.value()].size())});
  }

  Status Delete(const ObjectKey& key) override {
    if (fail_delete_) {
      return Status::Err(StorageError());
    }
    objects_.erase(key.value());
    return Status::Ok();
  }

  std::string PublicUrl(const ObjectKey& key) const override {
    return "http://test.invalid/uploads/" + key.value();
  }

  void SetFailPut(bool fail) {
    fail_put_ = fail;
  }
  void SetFailDelete(bool fail) {
    fail_delete_ = fail;
  }
  bool Has(const ObjectKey& key) const {
    return objects_.find(key.value()) != objects_.end();
  }
  const std::map<std::string, std::string>& Objects() const {
    return objects_;
  }

 private:
  static Error StorageError() {
    return Error{ErrorCode::kUnavailable, "fake media storage unavailable", "", ""};
  }

  std::map<std::string, std::string> objects_;
  bool fail_put_ = false;
  bool fail_delete_ = false;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_STORAGE_H_
