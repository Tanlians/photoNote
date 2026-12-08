#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "modules/media/application/cleanup_orphan_media.h"
#include "modules/media/application/delete_image.h"
#include "modules/media/application/get_image.h"
#include "modules/media/application/upload_image.h"
#include "modules/media/domain/media_object.h"
#include "shared/error.h"
#include "support/fake_clock.h"
#include "support/fake_content_hasher.h"
#include "support/fake_media_reference_checker.h"
#include "support/fake_media_repository.h"
#include "support/fake_media_storage.h"
#include "support/fake_random.h"

namespace imagenote {
namespace media {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

TimePoint FixedTime() {
  return TimePoint{std::chrono::milliseconds{1796032800123LL}};
}

std::string PngBytes() {
  return std::string("\x89PNG\r\n\x1a\n", 8) + "png-payload";
}

UploadImageRequest Request(std::string filename = "photo.png",
                           std::string content_type = "image/png", std::string bytes = PngBytes()) {
  UploadImageRequest request;
  request.owner_user_id = 7;
  request.filename = std::move(filename);
  request.content_type = std::move(content_type);
  request.bytes = std::move(bytes);
  return request;
}

class MediaApplicationTest : public ::testing::Test {
 protected:
  MediaApplicationTest()
      : clock_(FixedTime()),
        random_(3),
        repository_(),
        storage_(),
        hasher_(),
        references_(),
        upload_(repository_, storage_, hasher_, random_, clock_, 1024),
        get_(repository_, storage_),
        remove_(repository_, storage_, references_, clock_),
        cleanup_(repository_, storage_, clock_, std::chrono::hours{1}, 10) {
  }

  MediaView UploadValid() {
    auto result = upload_.Execute(Request());
    EXPECT_TRUE(result.ok()) << result.error().detail;
    return result.value();
  }

  FakeClock clock_;
  FakeRandom random_;
  FakeMediaRepository repository_;
  FakeMediaStorage storage_;
  FakeContentHasher hasher_;
  FakeMediaReferenceChecker references_;
  UploadImage upload_;
  GetImage get_;
  DeleteImage remove_;
  CleanupOrphanMedia cleanup_;
};

TEST_F(MediaApplicationTest, UploadsImageAndPersistsMetadata) {
  const MediaView view = UploadValid();
  EXPECT_EQ(view.id, 1u);
  EXPECT_EQ(view.mime_type, "image/png");
  EXPECT_EQ(view.size_bytes, PngBytes().size());
  EXPECT_NE(view.url.find("/uploads/"), std::string::npos);
  ASSERT_EQ(repository_.Objects().size(), 1u);
  ASSERT_TRUE(repository_.Objects()[0].object_key.has_value());
  EXPECT_EQ(repository_.Objects()[0].object_key->value().substr(34), ".png");
  EXPECT_EQ(repository_.Objects()[0].sha256, "sha256:" + PngBytes());
  EXPECT_EQ(repository_.Objects()[0].storage_schema_version, 2u);
  EXPECT_TRUE(storage_.Has(*repository_.Objects()[0].object_key));
}

TEST_F(MediaApplicationTest, RejectsInvalidImageMetadataAndLargeFiles) {
  auto wrong_mime = upload_.Execute(Request("photo.png", "image/jpeg"));
  ASSERT_FALSE(wrong_mime.ok());
  EXPECT_EQ(wrong_mime.error().code, ErrorCode::kInvalidArgument);

  auto wrong_extension = upload_.Execute(Request("photo.jpg", "image/png"));
  ASSERT_FALSE(wrong_extension.ok());
  EXPECT_EQ(wrong_extension.error().code, ErrorCode::kInvalidArgument);

  auto fake_image = upload_.Execute(Request("photo.png", "image/png", "not-an-image"));
  ASSERT_FALSE(fake_image.ok());
  EXPECT_EQ(fake_image.error().code, ErrorCode::kInvalidArgument);

  auto empty = upload_.Execute(Request("photo.png", "image/png", ""));
  ASSERT_FALSE(empty.ok());
  EXPECT_EQ(empty.error().code, ErrorCode::kInvalidArgument);

  UploadImage small_limit(repository_, storage_, hasher_, random_, clock_, 4);
  auto too_large = small_limit.Execute(Request());
  ASSERT_FALSE(too_large.ok());
  EXPECT_EQ(too_large.error().code, ErrorCode::kInvalidArgument);
}

TEST_F(MediaApplicationTest, HashFailureDoesNotStoreAnObject) {
  hasher_.SetFail(true);
  auto result = upload_.Execute(Request());
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kUnavailable);
  EXPECT_TRUE(storage_.Objects().empty());
  EXPECT_TRUE(repository_.Objects().empty());
}

TEST_F(MediaApplicationTest, DeletesObjectWhenMetadataInsertFails) {
  repository_.SetFailCreate(true);
  auto result = upload_.Execute(Request());
  ASSERT_FALSE(result.ok());
  EXPECT_TRUE(storage_.Objects().empty());
}

TEST_F(MediaApplicationTest, GetsAndDeletesOwnedMedia) {
  const MediaView uploaded = UploadValid();

  auto fetched = get_.Execute(uploaded.id);
  ASSERT_TRUE(fetched.ok()) << fetched.error().detail;
  EXPECT_EQ(fetched.value().url, uploaded.url);

  auto forbidden = remove_.Execute(uploaded.id, 8);
  ASSERT_FALSE(forbidden.ok());
  EXPECT_EQ(forbidden.error().code, ErrorCode::kPermissionDenied);

  const Status removed = remove_.Execute(uploaded.id, 7);
  ASSERT_TRUE(removed.ok()) << removed.error().detail;
  EXPECT_TRUE(repository_.Objects().empty());
  EXPECT_TRUE(storage_.Objects().empty());

  auto missing = get_.Execute(uploaded.id);
  ASSERT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kNotFound);
}

TEST_F(MediaApplicationTest, RefusesToDeleteReferencedMedia) {
  const MediaView uploaded = UploadValid();
  references_.SetReferenced(true);

  auto result = remove_.Execute(uploaded.id, 7);
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kConflict);
  EXPECT_TRUE(repository_.Objects()[0].status == MediaStatus::kActive);
  EXPECT_TRUE(storage_.Has(*repository_.Objects()[0].object_key));
}

TEST_F(MediaApplicationTest, CleanupDeletesOldUnreferencedMediaOnly) {
  const MediaView uploaded = UploadValid();

  // Too new: the grace period protects an in-progress composer.
  auto early = cleanup_.Execute();
  ASSERT_TRUE(early.ok()) << early.error().detail;
  EXPECT_EQ(early.value().deleted, 0u);
  EXPECT_EQ(repository_.Objects().size(), 1u);

  references_.SetReferenced(true);
  repository_.SetReferenced(uploaded.id, true);
  clock_.Advance(std::chrono::hours{2});
  auto referenced = cleanup_.Execute();
  ASSERT_TRUE(referenced.ok());
  EXPECT_EQ(referenced.value().deleted, 0u);
  EXPECT_EQ(repository_.Objects().size(), 1u);

  references_.SetReferenced(false);
  repository_.SetReferenced(uploaded.id, false);
  auto removed = cleanup_.Execute();
  ASSERT_TRUE(removed.ok()) << removed.error().detail;
  EXPECT_EQ(removed.value().deleted, 1u);
  EXPECT_TRUE(repository_.Objects().empty());
  EXPECT_TRUE(storage_.Objects().empty());
}

TEST_F(MediaApplicationTest, CleanupRetriesRowsLeftDeletingAfterStorageFailure) {
  UploadValid();
  clock_.Advance(std::chrono::hours{2});
  storage_.SetFailDelete(true);

  auto failed = cleanup_.Execute();
  ASSERT_TRUE(failed.ok()) << failed.error().detail;
  EXPECT_EQ(failed.value().deleted, 0u);
  EXPECT_EQ(failed.value().failed, 1u);
  ASSERT_EQ(repository_.Objects().size(), 1u);
  EXPECT_EQ(repository_.Objects()[0].status, MediaStatus::kDeleting);

  storage_.SetFailDelete(false);
  clock_.Advance(std::chrono::hours{2});
  auto retried = cleanup_.Execute();
  ASSERT_TRUE(retried.ok()) << retried.error().detail;
  EXPECT_EQ(retried.value().deleted, 1u);
  EXPECT_TRUE(repository_.Objects().empty());
}

TEST_F(MediaApplicationTest, KeepsDeletingStateWhenStorageDeleteFails) {
  const MediaView uploaded = UploadValid();
  storage_.SetFailDelete(true);

  auto result = remove_.Execute(uploaded.id, 7);
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kUnavailable);
  ASSERT_EQ(repository_.Objects().size(), 1u);
  EXPECT_EQ(repository_.Objects()[0].status, MediaStatus::kDeleting);

  auto hidden = get_.Execute(uploaded.id);
  ASSERT_FALSE(hidden.ok());
  EXPECT_EQ(hidden.error().code, ErrorCode::kNotFound);
}

}  // namespace
}  // namespace media
}  // namespace imagenote
