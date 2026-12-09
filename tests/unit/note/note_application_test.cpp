#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "modules/note/application/create_note.h"
#include "modules/note/application/delete_note.h"
#include "modules/note/application/get_note.h"
#include "modules/note/application/list_notes.h"
#include "modules/note/application/list_rankings.h"
#include "modules/note/application/list_user_notes.h"
#include "modules/note/application/update_note.h"
#include "modules/note/domain/note.h"
#include "shared/error.h"
#include "support/fake_clock.h"
#include "support/fake_media_lookup.h"
#include "support/fake_note_repository.h"

namespace imagenote {
namespace note {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

TimePoint FixedTime() {
  return TimePoint{std::chrono::seconds{1796032800}};
}

CreateNoteRequest Request(std::uint64_t author = 7, std::string title = "Hello") {
  CreateNoteRequest request;
  request.author_user_id = author;
  request.title = std::move(title);
  request.content = "content";
  request.media_ids = {2, 1};
  return request;
}

class NoteApplicationTest : public ::testing::Test {
 protected:
  NoteApplicationTest()
      : clock_(FixedTime()),
        media_(),
        repository_(),
        create_(repository_, media_, clock_),
        update_(repository_, media_, clock_),
        remove_(repository_),
        get_(repository_),
        list_(repository_),
        list_user_(repository_),
        rankings_(repository_) {
    media_.Add(1, 7, true);
    media_.Add(2, 7, true);
    media_.Add(3, 8, true);
    media_.Add(4, 7, false);
  }

  CreateNoteRequest Request2(std::string title = "Second") {
    CreateNoteRequest request;
    request.author_user_id = 7;
    request.title = std::move(title);
    request.content = "content";
    return request;
  }

  FakeClock clock_;
  FakeMediaLookup media_;
  FakeNoteRepository repository_;
  CreateNote create_;
  UpdateNote update_;
  DeleteNote remove_;
  GetNote get_;
  ListNotes list_;
  ListUserNotes list_user_;
  ListRankings rankings_;
};

TEST_F(NoteApplicationTest, CreatesNoteWithOwnedMedia) {
  auto result = create_.Execute(Request());
  ASSERT_TRUE(result.ok()) << result.error().detail;
  EXPECT_EQ(result.value().note.id, 1u);
  EXPECT_EQ(result.value().media_ids, std::vector<std::uint64_t>({2, 1}));
  EXPECT_EQ(repository_.Notes()[0].note.author_user_id, 7u);
}

TEST_F(NoteApplicationTest, RejectsMissingForeignAndInactiveMedia) {
  auto missing = create_.Execute(Request());
  ASSERT_TRUE(missing.ok());

  CreateNoteRequest foreign = Request();
  foreign.media_ids = {3};
  auto forbidden = create_.Execute(foreign);
  ASSERT_FALSE(forbidden.ok());
  EXPECT_EQ(forbidden.error().code, ErrorCode::kPermissionDenied);

  CreateNoteRequest inactive = Request();
  inactive.media_ids = {4};
  auto inactive_result = create_.Execute(inactive);
  ASSERT_FALSE(inactive_result.ok());
  EXPECT_EQ(inactive_result.error().code, ErrorCode::kInvalidArgument);

  CreateNoteRequest not_found = Request();
  not_found.media_ids = {99};
  auto not_found_result = create_.Execute(not_found);
  ASSERT_FALSE(not_found_result.ok());
  EXPECT_EQ(not_found_result.error().code, ErrorCode::kInvalidArgument);
}

TEST_F(NoteApplicationTest, UpdatesOnlyAuthorAndCanReplaceMedia) {
  const auto created = create_.Execute(Request());
  ASSERT_TRUE(created.ok());

  UpdateNoteRequest request;
  request.title = "Updated";
  request.media_ids = std::vector<std::uint64_t>{1};
  auto updated = update_.Execute(created.value().note.id, 7, request);
  ASSERT_TRUE(updated.ok()) << updated.error().detail;
  EXPECT_EQ(updated.value().note.title, "Updated");
  EXPECT_EQ(updated.value().media_ids, std::vector<std::uint64_t>({1}));

  auto forbidden = update_.Execute(created.value().note.id, 8, request);
  ASSERT_FALSE(forbidden.ok());
  EXPECT_EQ(forbidden.error().code, ErrorCode::kPermissionDenied);

  UpdateNoteRequest empty;
  auto invalid = update_.Execute(created.value().note.id, 7, empty);
  ASSERT_FALSE(invalid.ok());
  EXPECT_EQ(invalid.error().code, ErrorCode::kInvalidArgument);
}

TEST_F(NoteApplicationTest, GetsAndDeletesOwnedNote) {
  const auto created = create_.Execute(Request());
  ASSERT_TRUE(created.ok());

  auto fetched = get_.Execute(created.value().note.id);
  ASSERT_TRUE(fetched.ok());
  EXPECT_EQ(fetched.value().note.title, "Hello");

  auto forbidden = remove_.Execute(created.value().note.id, 8);
  ASSERT_FALSE(forbidden.ok());
  EXPECT_EQ(forbidden.error().code, ErrorCode::kPermissionDenied);

  ASSERT_TRUE(remove_.Execute(created.value().note.id, 7).ok());
  auto missing = get_.Execute(created.value().note.id);
  ASSERT_FALSE(missing.ok());
  EXPECT_EQ(missing.error().code, ErrorCode::kNotFound);
}

TEST_F(NoteApplicationTest, PaginatesLatestAndUserLists) {
  auto first = create_.Execute(Request(7, "First"));
  ASSERT_TRUE(first.ok());
  clock_.Advance(std::chrono::seconds(1));
  auto second = create_.Execute(Request(7, "Second"));
  ASSERT_TRUE(second.ok());
  clock_.Advance(std::chrono::seconds(1));
  CreateNoteRequest third_request = Request(8, "Third");
  third_request.media_ids.clear();
  auto third = create_.Execute(third_request);
  ASSERT_TRUE(third.ok());

  auto page1 = list_.Execute(std::nullopt, 2);
  ASSERT_TRUE(page1.ok()) << page1.error().detail;
  ASSERT_EQ(page1.value().notes.size(), 2u);
  EXPECT_EQ(page1.value().notes[0].note.title, "Third");
  EXPECT_EQ(page1.value().notes[1].note.title, "Second");
  ASSERT_TRUE(page1.value().next_cursor.has_value());

  auto cursor = DecodeNoteCursor(*page1.value().next_cursor);
  ASSERT_TRUE(cursor.ok());
  auto page2 = list_.Execute(cursor.value(), 2);
  ASSERT_TRUE(page2.ok());
  ASSERT_EQ(page2.value().notes.size(), 1u);
  EXPECT_EQ(page2.value().notes[0].note.title, "First");
  EXPECT_FALSE(page2.value().next_cursor.has_value());

  auto user_page = list_user_.Execute(7, std::nullopt, 10);
  ASSERT_TRUE(user_page.ok());
  ASSERT_EQ(user_page.value().notes.size(), 2u);
  EXPECT_EQ(user_page.value().notes[0].note.title, "Second");
}

TEST_F(NoteApplicationTest, DetailViewsIncrementCounter) {
  const auto created = create_.Execute(Request());
  ASSERT_TRUE(created.ok());
  EXPECT_EQ(created.value().note.view_count, 0u);

  auto first = get_.Execute(created.value().note.id);
  ASSERT_TRUE(first.ok());
  EXPECT_EQ(first.value().note.view_count, 1u);

  auto second = get_.Execute(created.value().note.id);
  ASSERT_TRUE(second.ok());
  EXPECT_EQ(second.value().note.view_count, 2u);
}

TEST_F(NoteApplicationTest, RanksByLikesAndViews) {
  auto first = create_.Execute(Request(7, "First"));
  ASSERT_TRUE(first.ok());
  auto second = create_.Execute(Request(7, "Second"));
  ASSERT_TRUE(second.ok());

  repository_.SetLikeCount(second.value().note.id, 5);
  (void)get_.Execute(first.value().note.id);
  (void)get_.Execute(first.value().note.id);

  ListRankingsRequest by_likes;
  by_likes.sort = RankingSort::kLikes;
  auto likes = rankings_.Execute(by_likes);
  ASSERT_TRUE(likes.ok()) << likes.error().detail;
  ASSERT_EQ(likes.value().notes.size(), 2u);
  EXPECT_FALSE(likes.value().next_cursor.has_value());
  EXPECT_EQ(likes.value().notes[0].note.note.title, "Second");
  EXPECT_EQ(likes.value().notes[0].like_count, 5u);

  ListRankingsRequest by_views;
  by_views.sort = RankingSort::kViews;
  auto views = rankings_.Execute(by_views);
  ASSERT_TRUE(views.ok());
  ASSERT_EQ(views.value().notes.size(), 2u);
  EXPECT_EQ(views.value().notes[0].note.note.title, "First");
  EXPECT_EQ(views.value().notes[0].note.note.view_count, 2u);

  ListRankingsRequest first_page;
  first_page.sort = RankingSort::kLikes;
  first_page.limit = 1;
  auto page1 = rankings_.Execute(first_page);
  ASSERT_TRUE(page1.ok()) << page1.error().detail;
  ASSERT_EQ(page1.value().notes.size(), 1u);
  ASSERT_TRUE(page1.value().next_cursor.has_value());

  auto cursor = DecodeRankingCursor(*page1.value().next_cursor);
  ASSERT_TRUE(cursor.ok()) << cursor.error().detail;
  EXPECT_EQ(cursor.value().sort, RankingSort::kLikes);
  EXPECT_EQ(cursor.value().score, 5u);

  ListRankingsRequest second_page;
  second_page.sort = RankingSort::kLikes;
  second_page.limit = 1;
  second_page.cursor = cursor.value();
  auto page2 = rankings_.Execute(second_page);
  ASSERT_TRUE(page2.ok()) << page2.error().detail;
  ASSERT_EQ(page2.value().notes.size(), 1u);
  EXPECT_EQ(page2.value().notes[0].note.note.title, "First");
  EXPECT_FALSE(page2.value().next_cursor.has_value());

  ListRankingsRequest mismatched = second_page;
  mismatched.sort = RankingSort::kViews;
  auto mismatch = rankings_.Execute(mismatched);
  ASSERT_FALSE(mismatch.ok());
  EXPECT_EQ(mismatch.error().code, ErrorCode::kInvalidArgument);

  ListRankingsRequest invalid;
  invalid.limit = 0;
  auto rejected = rankings_.Execute(invalid);
  ASSERT_FALSE(rejected.ok());
  EXPECT_EQ(rejected.error().code, ErrorCode::kInvalidArgument);
}

}  // namespace
}  // namespace note
}  // namespace imagenote
