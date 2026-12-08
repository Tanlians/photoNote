#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_REPOSITORY_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_REPOSITORY_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "modules/media/domain/media_object.h"
#include "modules/media/ports/media_repository.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace media {

class FakeMediaRepository final : public IMediaRepository {
 public:
  Result<std::uint64_t> Create(const MediaObject& object) override {
    if (fail_create_) {
      return Result<std::uint64_t>::Err(
          Error{ErrorCode::kUnavailable, "fake media repository unavailable", "", ""});
    }
    MediaObject stored = object;
    stored.id = ++next_id_;
    objects_.push_back(std::move(stored));
    return Result<std::uint64_t>::Ok(objects_.back().id);
  }

  Result<std::optional<MediaObject>> FindById(std::uint64_t id) override {
    for (const MediaObject& object : objects_) {
      if (object.id == id) {
        return Result<std::optional<MediaObject>>::Ok(object);
      }
    }
    return Result<std::optional<MediaObject>>::Ok(std::nullopt);
  }

  Status MarkDeleting(std::uint64_t id, std::chrono::system_clock::time_point updated_at) override {
    if (fail_delete_) {
      return Status::Err(
          Error{ErrorCode::kUnavailable, "fake media repository unavailable", "", ""});
    }
    for (MediaObject& object : objects_) {
      if (object.id == id) {
        object.status = MediaStatus::kDeleting;
        object.updated_at = updated_at;
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "media not found", "", ""});
  }

  Result<std::vector<MediaObject>> ListOrphanedBefore(
      std::chrono::system_clock::time_point created_before, std::size_t limit) override {
    if (fail_delete_) {
      return Result<std::vector<MediaObject>>::Err(
          Error{ErrorCode::kUnavailable, "fake media repository unavailable", "", ""});
    }
    std::vector<MediaObject> found;
    for (const MediaObject& object : objects_) {
      if (found.size() >= limit) break;
      if (object.status == MediaStatus::kActive && object.created_at < created_before &&
          referenced_.find(object.id) == referenced_.end()) {
        found.push_back(object);
      }
    }
    return Result<std::vector<MediaObject>>::Ok(std::move(found));
  }

  Result<std::vector<MediaObject>> ListDeletingBefore(
      std::chrono::system_clock::time_point updated_before, std::size_t limit) override {
    if (fail_delete_) {
      return Result<std::vector<MediaObject>>::Err(
          Error{ErrorCode::kUnavailable, "fake media repository unavailable", "", ""});
    }
    std::vector<MediaObject> found;
    for (const MediaObject& object : objects_) {
      if (found.size() >= limit) break;
      if (object.status == MediaStatus::kDeleting && object.updated_at < updated_before) {
        found.push_back(object);
      }
    }
    return Result<std::vector<MediaObject>>::Ok(std::move(found));
  }

  Result<bool> MarkDeletingIfUnreferenced(
      std::uint64_t id, std::chrono::system_clock::time_point created_before,
      std::chrono::system_clock::time_point updated_at) override {
    if (fail_delete_) {
      return Result<bool>::Err(
          Error{ErrorCode::kUnavailable, "fake media repository unavailable", "", ""});
    }
    for (MediaObject& object : objects_) {
      if (object.id != id) continue;
      if (object.status != MediaStatus::kActive || object.created_at >= created_before ||
          referenced_.find(id) != referenced_.end()) {
        return Result<bool>::Ok(false);
      }
      object.status = MediaStatus::kDeleting;
      object.updated_at = updated_at;
      return Result<bool>::Ok(true);
    }
    return Result<bool>::Ok(false);
  }

  Status Delete(std::uint64_t id) override {
    if (fail_delete_) {
      return Status::Err(
          Error{ErrorCode::kUnavailable, "fake media repository unavailable", "", ""});
    }
    for (auto it = objects_.begin(); it != objects_.end(); ++it) {
      if (it->id == id) {
        objects_.erase(it);
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "media not found", "", ""});
  }

  void SetFailCreate(bool fail) {
    fail_create_ = fail;
  }
  void SetFailDelete(bool fail) {
    fail_delete_ = fail;
  }
  void SetReferenced(std::uint64_t id, bool referenced) {
    if (referenced) {
      referenced_.insert(id);
    } else {
      referenced_.erase(id);
    }
  }
  const std::vector<MediaObject>& Objects() const {
    return objects_;
  }

 private:
  std::vector<MediaObject> objects_;
  std::set<std::uint64_t> referenced_;
  std::uint64_t next_id_ = 0;
  bool fail_create_ = false;
  bool fail_delete_ = false;
};

}  // namespace media
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_REPOSITORY_H_
