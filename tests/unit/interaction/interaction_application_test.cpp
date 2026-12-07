#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>

#include "modules/interaction/application/add_comment.h"
#include "modules/interaction/application/delete_comment.h"
#include "modules/interaction/application/get_interaction_summary.h"
#include "modules/interaction/application/get_like_state.h"
#include "modules/interaction/application/like_note.h"
#include "modules/interaction/application/list_comments.h"
#include "modules/interaction/application/unlike_note.h"
#include "shared/error.h"
#include "support/fake_clock.h"
#include "support/fake_comment_repository.h"
#include "support/fake_like_repository.h"
#include "support/fake_note_lookup.h"

namespace imagenote {
namespace interaction {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

TimePoint FixedTime() {
  return TimePoint{std::chrono::seconds{1796032800}};
}

class InteractionApplicationTest : public ::testing::Test {
 protected:
  InteractionApplicationTest()
      : clock_(FixedTime()),
        notes_(),
        comments_(),
        likes_(),
        add_comment_(comments_, notes_, clock_),
        list_comments_(comments_, notes_),
        delete_comment_(comments_),
        like_note_(likes_, notes_, clock_),
        unlike_note_(likes_, notes_),
        interaction_summary_(comments_, likes_, notes_),
        like_state_(likes_, notes_) {
    notes_.Add(1);
  }

  AddCommentRequest Request(std::uint64_t author = 7, std::string content = "hello") {
    AddCommentRequest request;
    request.note_id = 1;
    request.author_user_id = author;
    request.content = std::move(content);
    return request;
  }

  FakeClock clock_;
  FakeNoteLookup notes_;
  FakeCommentRepository comments_;
  FakeLikeRepository likes_;
  AddComment add_comment_;
  ListComments list_comments_;
  DeleteComment delete_comment_;
  LikeNote like_note_;
  UnlikeNote unlike_note_;
  GetInteractionSummary interaction_summary_;
  GetLikeState like_state_;
};

TEST_F(InteractionApplicationTest, AddsListsAndDeletesComments) {
  auto first = add_comment_.Execute(Request(7, "first"));
  ASSERT_TRUE(first.ok()) << first.error().detail;
  clock_.Advance(std::chrono::seconds(1));
  auto second = add_comment_.Execute(Request(8, "second"));
  ASSERT_TRUE(second.ok());

  auto comments = list_comments_.Execute(1, 50);
  ASSERT_TRUE(comments.ok());
  ASSERT_EQ(comments.value().size(), 2u);
  EXPECT_EQ(comments.value()[0].content, "first");
  EXPECT_EQ(comments.value()[1].content, "second");

  auto forbidden = delete_comment_.Execute(first.value().id, 8);
  ASSERT_FALSE(forbidden.ok());
  EXPECT_EQ(forbidden.error().code, ErrorCode::kPermissionDenied);

  ASSERT_TRUE(delete_comment_.Execute(first.value().id, 7).ok());
  auto after = list_comments_.Execute(1, 50);
  ASSERT_TRUE(after.ok());
  ASSERT_EQ(after.value().size(), 1u);
  EXPECT_EQ(after.value()[0].content, "second");
}

TEST_F(InteractionApplicationTest, RejectsCommentsForMissingNote) {
  notes_.Remove(1);
  auto result = add_comment_.Execute(Request());
  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.error().code, ErrorCode::kNotFound);

  auto list = list_comments_.Execute(1, 50);
  ASSERT_FALSE(list.ok());
  EXPECT_EQ(list.error().code, ErrorCode::kNotFound);
}

TEST_F(InteractionApplicationTest, SummarizesLikesAndComments) {
  auto empty = interaction_summary_.Execute(1);
  ASSERT_TRUE(empty.ok());
  EXPECT_EQ(empty.value().like_count, 0u);
  EXPECT_EQ(empty.value().comment_count, 0u);

  ASSERT_TRUE(add_comment_.Execute(Request(7, "first")).ok());
  ASSERT_TRUE(add_comment_.Execute(Request(8, "second")).ok());
  ASSERT_TRUE(like_note_.Execute(1, 7).ok());

  auto summary = interaction_summary_.Execute(1);
  ASSERT_TRUE(summary.ok());
  EXPECT_EQ(summary.value().like_count, 1u);
  EXPECT_EQ(summary.value().comment_count, 2u);

  auto liked = like_state_.Execute(1, 7);
  ASSERT_TRUE(liked.ok());
  EXPECT_TRUE(liked.value().liked);
  EXPECT_EQ(liked.value().like_count, 1u);

  auto not_liked = like_state_.Execute(1, 8);
  ASSERT_TRUE(not_liked.ok());
  EXPECT_FALSE(not_liked.value().liked);
  EXPECT_EQ(not_liked.value().like_count, 1u);
}

TEST_F(InteractionApplicationTest, RejectsSummaryAndLikeStateForMissingNote) {
  notes_.Remove(1);

  auto summary = interaction_summary_.Execute(1);
  ASSERT_FALSE(summary.ok());
  EXPECT_EQ(summary.error().code, ErrorCode::kNotFound);

  auto state = like_state_.Execute(1, 7);
  ASSERT_FALSE(state.ok());
  EXPECT_EQ(state.error().code, ErrorCode::kNotFound);
}

TEST_F(InteractionApplicationTest, LikeStateRequiresUser) {
  auto state = like_state_.Execute(1, 0);
  ASSERT_FALSE(state.ok());
  EXPECT_EQ(state.error().code, ErrorCode::kUnauthenticated);
}

TEST_F(InteractionApplicationTest, LikesAreIdempotentAndCounted) {
  auto first = like_note_.Execute(1, 7);
  ASSERT_TRUE(first.ok()) << first.error().detail;
  EXPECT_TRUE(first.value().liked);
  EXPECT_EQ(first.value().like_count, 1u);

  auto duplicate = like_note_.Execute(1, 7);
  ASSERT_TRUE(duplicate.ok());
  EXPECT_EQ(duplicate.value().like_count, 1u);
  EXPECT_EQ(likes_.size(), 1u);

  auto other = like_note_.Execute(1, 8);
  ASSERT_TRUE(other.ok());
  EXPECT_EQ(other.value().like_count, 2u);

  auto removed = unlike_note_.Execute(1, 7);
  ASSERT_TRUE(removed.ok());
  EXPECT_FALSE(removed.value().liked);
  EXPECT_EQ(removed.value().like_count, 1u);

  auto removed_again = unlike_note_.Execute(1, 7);
  ASSERT_TRUE(removed_again.ok());
  EXPECT_EQ(removed_again.value().like_count, 1u);
}

}  // namespace
}  // namespace interaction
}  // namespace imagenote
