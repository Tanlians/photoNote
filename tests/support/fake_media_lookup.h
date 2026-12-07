#ifndef IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_LOOKUP_H_
#define IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_LOOKUP_H_

#include <cstdint>
#include <map>
#include <optional>

#include "modules/note/ports/media_lookup.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class FakeMediaLookup final : public IMediaLookup {
 public:
  void Add(std::uint64_t id, std::uint64_t owner_user_id, bool active = true) {
    references_[id] = MediaReference{id, owner_user_id, active};
  }

  Result<std::optional<MediaReference>> Find(std::uint64_t media_id) override {
    const auto it = references_.find(media_id);
    if (it == references_.end()) {
      return Result<std::optional<MediaReference>>::Ok(std::nullopt);
    }
    return Result<std::optional<MediaReference>>::Ok(it->second);
  }

 private:
  std::map<std::uint64_t, MediaReference> references_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_TESTS_SUPPORT_FAKE_MEDIA_LOOKUP_H_
