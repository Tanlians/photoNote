#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_COMMENT_REPOSITORY_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_COMMENT_REPOSITORY_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "modules/interaction/domain/comment.h"
#include "modules/interaction/ports/comment_repository.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class FakeCommentRepository final : public ICommentRepository {
 public:
  Result<std::uint64_t> Create(const Comment& comment) override {
    Comment stored = comment;
    stored.id = ++next_id_;
    comments_.push_back(std::move(stored));
    return Result<std::uint64_t>::Ok(comments_.back().id);
  }

  Result<std::optional<Comment>> FindById(std::uint64_t comment_id) override {
    for (const Comment& comment : comments_) {
      if (comment.id == comment_id) {
        return Result<std::optional<Comment>>::Ok(comment);
      }
    }
    return Result<std::optional<Comment>>::Ok(std::nullopt);
  }

  Status Delete(std::uint64_t comment_id) override {
    for (auto it = comments_.begin(); it != comments_.end(); ++it) {
      if (it->id == comment_id) {
        comments_.erase(it);
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "comment not found", "", ""});
  }

  Result<std::vector<Comment>> ListByNote(std::uint64_t note_id, std::size_t limit) override {
    std::vector<Comment> found;
    for (const Comment& comment : comments_) {
      if (comment.note_id == note_id) found.push_back(comment);
    }
    std::sort(found.begin(), found.end(), [](const Comment& lhs, const Comment& rhs) {
      if (lhs.created_at != rhs.created_at) return lhs.created_at < rhs.created_at;
      return lhs.id < rhs.id;
    });
    if (found.size() > limit) found.resize(limit);
    return Result<std::vector<Comment>>::Ok(std::move(found));
  }

  Result<std::uint64_t> Count(std::uint64_t note_id) override {
    std::uint64_t count = 0;
    for (const Comment& comment : comments_) {
      if (comment.note_id == note_id) ++count;
    }
    return Result<std::uint64_t>::Ok(count);
  }

  const std::vector<Comment>& Comments() const {
    return comments_;
  }

 private:
  std::vector<Comment> comments_;
  std::uint64_t next_id_ = 0;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_COMMENT_REPOSITORY_H_
