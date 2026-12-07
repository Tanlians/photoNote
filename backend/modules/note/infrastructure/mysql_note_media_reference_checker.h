#ifndef IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MYSQL_NOTE_MEDIA_REFERENCE_CHECKER_H_
#define IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MYSQL_NOTE_MEDIA_REFERENCE_CHECKER_H_

#include <cstdint>

#include "modules/media/ports/media_reference_checker.h"
#include "platform/mysql/mysql_client.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class MySqlNoteMediaReferenceChecker final : public media::IMediaReferenceChecker {
 public:
  explicit MySqlNoteMediaReferenceChecker(IMySqlClient& client);

  Result<bool> IsReferenced(std::uint64_t media_id) override;

 private:
  IMySqlClient& client_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_INFRASTRUCTURE_MYSQL_NOTE_MEDIA_REFERENCE_CHECKER_H_
