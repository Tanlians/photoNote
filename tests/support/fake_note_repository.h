#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_NOTE_REPOSITORY_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_NOTE_REPOSITORY_H_

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "modules/note/domain/note.h"
#include "modules/note/domain/note_cursor.h"
#include "modules/note/ports/note_repository.h"
#include "shared/error.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class FakeNoteRepository final : public INoteRepository {
 public:
  Result<std::uint64_t> Create(const Note& note,
                               const std::vector<std::uint64_t>& media_ids) override {
    NoteWithMedia object;
    object.note = note;
    object.note.id = ++next_id_;
    object.media_ids = media_ids;
    notes_.push_back(std::move(object));
    return Result<std::uint64_t>::Ok(notes_.back().note.id);
  }

  Result<std::optional<NoteWithMedia>> FindById(std::uint64_t note_id) override {
    for (const NoteWithMedia& note : notes_) {
      if (note.note.id == note_id) {
        return Result<std::optional<NoteWithMedia>>::Ok(note);
      }
    }
    return Result<std::optional<NoteWithMedia>>::Ok(std::nullopt);
  }

  Status Update(const Note& note, const std::vector<std::uint64_t>& media_ids,
                std::chrono::system_clock::time_point updated_at) override {
    for (NoteWithMedia& existing : notes_) {
      if (existing.note.id == note.id) {
        existing.note = note;
        existing.note.updated_at = updated_at;
        existing.media_ids = media_ids;
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }

  Status Delete(std::uint64_t note_id) override {
    for (auto it = notes_.begin(); it != notes_.end(); ++it) {
      if (it->note.id == note_id) {
        notes_.erase(it);
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }

  Status IncrementViewCount(std::uint64_t note_id) override {
    for (NoteWithMedia& note : notes_) {
      if (note.note.id == note_id) {
        ++note.note.view_count;
        return Status::Ok();
      }
    }
    return Status::Err(Error{ErrorCode::kNotFound, "note not found", "", ""});
  }

  Result<NotePage> ListLatest(const std::optional<NoteCursor>& cursor, std::size_t limit) override {
    return List(std::nullopt, cursor, limit);
  }

  Result<NotePage> ListByUser(std::uint64_t author_user_id, const std::optional<NoteCursor>& cursor,
                              std::size_t limit) override {
    return List(author_user_id, cursor, limit);
  }

  Result<RankingPage> ListRanked(RankingSort sort, const std::optional<RankingCursor>& cursor,
                                 std::size_t limit) override {
    std::vector<RankedNote> ranked;
    for (const NoteWithMedia& note : notes_) {
      RankedNote item;
      item.note = note;
      item.like_count = like_counts_[note.note.id];
      item.comment_count = comment_counts_[note.note.id];
      ranked.push_back(std::move(item));
    }
    std::sort(ranked.begin(), ranked.end(), [sort](const RankedNote& lhs, const RankedNote& rhs) {
      const std::uint64_t lhs_value =
          sort == RankingSort::kLikes ? lhs.like_count : lhs.note.note.view_count;
      const std::uint64_t rhs_value =
          sort == RankingSort::kLikes ? rhs.like_count : rhs.note.note.view_count;
      if (lhs_value != rhs_value) return lhs_value > rhs_value;
      if (lhs.note.note.created_at != rhs.note.note.created_at) {
        return lhs.note.note.created_at > rhs.note.note.created_at;
      }
      return lhs.note.note.id > rhs.note.note.id;
    });
    if (cursor.has_value()) {
      ranked.erase(std::remove_if(ranked.begin(), ranked.end(),
                                  [&](const RankedNote& item) {
                                    const std::uint64_t score = sort == RankingSort::kLikes
                                                                    ? item.like_count
                                                                    : item.note.note.view_count;
                                    if (score != cursor->score) return score > cursor->score;
                                    if (item.note.note.created_at != cursor->created_at) {
                                      return item.note.note.created_at > cursor->created_at;
                                    }
                                    return item.note.note.id >= cursor->id;
                                  }),
                   ranked.end());
    }
    RankingPage page;
    page.has_more = ranked.size() > limit;
    if (page.has_more) ranked.resize(limit);
    page.notes = std::move(ranked);
    return Result<RankingPage>::Ok(std::move(page));
  }

  void SetLikeCount(std::uint64_t note_id, std::uint64_t count) {
    like_counts_[note_id] = count;
  }

  void SetCommentCount(std::uint64_t note_id, std::uint64_t count) {
    comment_counts_[note_id] = count;
  }

  const std::vector<NoteWithMedia>& Notes() const {
    return notes_;
  }

 private:
  Result<NotePage> List(std::optional<std::uint64_t> author,
                        const std::optional<NoteCursor>& cursor, std::size_t limit) {
    std::vector<NoteWithMedia> filtered;
    for (const NoteWithMedia& note : notes_) {
      if (author.has_value() && note.note.author_user_id != *author) {
        continue;
      }
      if (cursor.has_value()) {
        const bool after =
            note.note.created_at < cursor->created_at ||
            (note.note.created_at == cursor->created_at && note.note.id < cursor->id);
        if (!after) {
          continue;
        }
      }
      filtered.push_back(note);
    }
    std::sort(filtered.begin(), filtered.end(),
              [](const NoteWithMedia& lhs, const NoteWithMedia& rhs) {
                if (lhs.note.created_at != rhs.note.created_at) {
                  return lhs.note.created_at > rhs.note.created_at;
                }
                return lhs.note.id > rhs.note.id;
              });
    NotePage page;
    page.has_more = filtered.size() > limit;
    if (page.has_more) {
      filtered.resize(limit);
    }
    page.notes = std::move(filtered);
    return Result<NotePage>::Ok(std::move(page));
  }

  std::vector<NoteWithMedia> notes_;
  std::map<std::uint64_t, std::uint64_t> like_counts_;
  std::map<std::uint64_t, std::uint64_t> comment_counts_;
  std::uint64_t next_id_ = 0;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_NOTE_REPOSITORY_H_
