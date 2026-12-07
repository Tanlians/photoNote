#ifndef IMAGENOTE_MODULES_INTERACTION_PORTS_LIKE_REPOSITORY_H_
#define IMAGENOTE_MODULES_INTERACTION_PORTS_LIKE_REPOSITORY_H_

#include <chrono>
#include <cstdint>

#include "shared/result.h"

namespace imagenote {
namespace interaction {

class ILikeRepository {
 public:
  virtual ~ILikeRepository() = default;

  virtual Status Add(std::uint64_t user_id, std::uint64_t note_id,
                     std::chrono::system_clock::time_point created_at) = 0;
  virtual Status Remove(std::uint64_t user_id, std::uint64_t note_id) = 0;
  virtual Result<std::uint64_t> Count(std::uint64_t note_id) = 0;
  virtual Result<bool> IsLiked(std::uint64_t user_id, std::uint64_t note_id) = 0;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_PORTS_LIKE_REPOSITORY_H_
