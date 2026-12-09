#ifndef IMAGENOTE_MODULES_NOTE_DELIVERY_HTTP_NOTE_DTO_H_
#define IMAGENOTE_MODULES_NOTE_DELIVERY_HTTP_NOTE_DTO_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "delivery/http/http_request.h"
#include "delivery/http/json_object.h"
#include "modules/note/application/create_note.h"
#include "modules/note/application/list_notes.h"
#include "modules/note/application/list_rankings.h"
#include "modules/note/application/update_note.h"
#include "modules/note/domain/note.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

struct CreateNoteDto {
  std::string title;
  std::string content;
  std::vector<std::uint64_t> media_ids;
};

struct UpdateNoteDto {
  std::optional<std::string> title;
  std::optional<std::string> content;
  std::optional<std::vector<std::uint64_t>> media_ids;
};

struct ListNotesQuery {
  std::optional<NoteCursor> cursor;
  std::size_t limit = 20;
};

Result<CreateNoteDto> ParseCreateNote(const HttpRequestContext& request);
Result<UpdateNoteDto> ParseUpdateNote(const HttpRequestContext& request);
Result<ListNotesQuery> ParseListNotesQuery(const HttpRequestContext& request);
Result<ListRankingsRequest> ParseListRankingsQuery(const HttpRequestContext& request);

JsonObject NoteJson(const NoteWithMedia& note);
JsonObject NoteListJson(const NoteListResult& result);
JsonObject RankedNoteJson(const RankedNote& note);
JsonObject RankingListJson(const RankingListResult& result, RankingSort sort);

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_DELIVERY_HTTP_NOTE_DTO_H_
