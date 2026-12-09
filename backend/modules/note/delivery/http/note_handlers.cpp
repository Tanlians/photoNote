#include "modules/note/delivery/http/note_handlers.h"

#include <charconv>
#include <cstdint>
#include <string>
#include <system_error>
#include <utility>

#include "delivery/http/json_response.h"
#include "modules/note/delivery/http/note_dto.h"
#include "shared/error.h"

namespace imagenote {
namespace note {
namespace {

Error Unauthenticated() {
  return Error{ErrorCode::kUnauthenticated, "unauthenticated", "", ""};
}

Error Invalid(const char* detail) {
  return Error{ErrorCode::kInvalidArgument, "invalid request", detail, ""};
}

Status Success(const JsonObject& data, const HttpRequestContext& request, HttpResponse& response,
               int status = 200) {
  response.status = status;
  response.body = JsonResponse::Success(data, request.request_id);
  return Status::Ok();
}

Result<std::uint64_t> PathId(const HttpRequestContext& request, const char* name) {
  const auto it = request.path_params.find(name);
  if (it == request.path_params.end() || it->second.empty()) {
    return Result<std::uint64_t>::Err(Invalid("missing id"));
  }
  std::uint64_t value = 0;
  const char* begin = it->second.data();
  const char* end = begin + it->second.size();
  const auto parsed = std::from_chars(begin, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end || value == 0) {
    return Result<std::uint64_t>::Err(Invalid("invalid id"));
  }
  return Result<std::uint64_t>::Ok(value);
}

}  // namespace

NoteHandlers::NoteHandlers(CreateNote& create, UpdateNote& update, DeleteNote& remove, GetNote& get,
                           ListNotes& list, ListUserNotes& list_user, ListRankings& rankings)
    : create_(create),
      update_(update),
      remove_(remove),
      get_(get),
      list_(list),
      list_user_(list_user),
      rankings_(rankings) {
}

Status NoteHandlers::Create(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto dto = ParseCreateNote(request);
  if (!dto.ok()) return Status::Err(dto.error());

  CreateNoteDto parsed = std::move(dto).value();
  CreateNoteRequest use_case;
  use_case.author_user_id = request.user_id.value();
  use_case.title = std::move(parsed.title);
  use_case.content = std::move(parsed.content);
  use_case.media_ids = std::move(parsed.media_ids);
  auto note = create_.Execute(use_case);
  if (!note.ok()) return Status::Err(note.error());

  JsonObject data;
  data.AddObject("note", NoteJson(note.value()));
  return Success(data, request, response, 201);
}

Status NoteHandlers::Update(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto dto = ParseUpdateNote(request);
  if (!dto.ok()) return Status::Err(dto.error());

  UpdateNoteDto parsed = std::move(dto).value();
  UpdateNoteRequest use_case;
  use_case.title = std::move(parsed.title);
  use_case.content = std::move(parsed.content);
  use_case.media_ids = std::move(parsed.media_ids);
  auto note = update_.Execute(note_id.value(), request.user_id.value(), use_case);
  if (!note.ok()) return Status::Err(note.error());

  JsonObject data;
  data.AddObject("note", NoteJson(note.value()));
  return Success(data, request, response);
}

Status NoteHandlers::Delete(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  const Status removed = remove_.Execute(note_id.value(), request.user_id.value());
  if (!removed.ok()) return removed;
  JsonObject data;
  return Success(data, request, response);
}

Status NoteHandlers::Get(const HttpRequestContext& request, HttpResponse& response) const {
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto note = get_.Execute(note_id.value());
  if (!note.ok()) return Status::Err(note.error());
  JsonObject data;
  data.AddObject("note", NoteJson(note.value()));
  return Success(data, request, response);
}

Status NoteHandlers::List(const HttpRequestContext& request, HttpResponse& response) const {
  auto query = ParseListNotesQuery(request);
  if (!query.ok()) return Status::Err(query.error());
  auto result = list_.Execute(query.value().cursor, query.value().limit);
  if (!result.ok()) return Status::Err(result.error());
  return Success(NoteListJson(result.value()), request, response);
}

Status NoteHandlers::ListUser(const HttpRequestContext& request, HttpResponse& response) const {
  auto user_id = PathId(request, "user_id");
  if (!user_id.ok()) return Status::Err(user_id.error());
  auto query = ParseListNotesQuery(request);
  if (!query.ok()) return Status::Err(query.error());
  auto result = list_user_.Execute(user_id.value(), query.value().cursor, query.value().limit);
  if (!result.ok()) return Status::Err(result.error());
  return Success(NoteListJson(result.value()), request, response);
}

Status NoteHandlers::Rankings(const HttpRequestContext& request, HttpResponse& response) const {
  auto query = ParseListRankingsQuery(request);
  if (!query.ok()) return Status::Err(query.error());
  auto result = rankings_.Execute(query.value());
  if (!result.ok()) return Status::Err(result.error());
  return Success(RankingListJson(result.value(), query.value().sort), request, response);
}

}  // namespace note
}  // namespace imagenote
