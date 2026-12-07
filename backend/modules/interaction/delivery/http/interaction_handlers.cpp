#include "modules/interaction/delivery/http/interaction_handlers.h"

#include <charconv>
#include <cstdint>
#include <string>
#include <system_error>
#include <utility>

#include "delivery/http/json_response.h"
#include "modules/interaction/delivery/http/comment_dto.h"
#include "shared/error.h"

namespace imagenote {
namespace interaction {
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

InteractionHandlers::InteractionHandlers(AddComment& add_comment, ListComments& list_comments,
                                         DeleteComment& delete_comment, LikeNote& like_note,
                                         UnlikeNote& unlike_note, GetInteractionSummary& summary,
                                         GetLikeState& like_state)
    : add_comment_(add_comment),
      list_comments_(list_comments),
      delete_comment_(delete_comment),
      like_note_(like_note),
      unlike_note_(unlike_note),
      summary_(summary),
      like_state_(like_state) {
}

Status InteractionHandlers::List(const HttpRequestContext& request, HttpResponse& response) const {
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto limit = ParseCommentLimit(request);
  if (!limit.ok()) return Status::Err(limit.error());
  auto comments = list_comments_.Execute(note_id.value(), limit.value());
  if (!comments.ok()) return Status::Err(comments.error());
  return Success(CommentListJson(comments.value()), request, response);
}

Status InteractionHandlers::Add(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto dto = ParseCommentContent(request);
  if (!dto.ok()) return Status::Err(dto.error());

  AddCommentRequest use_case;
  use_case.note_id = note_id.value();
  use_case.author_user_id = request.user_id.value();
  use_case.content = std::move(dto).value().content;
  auto comment = add_comment_.Execute(use_case);
  if (!comment.ok()) return Status::Err(comment.error());
  JsonObject data;
  data.AddObject("comment", CommentJson(comment.value()));
  return Success(data, request, response, 201);
}

Status InteractionHandlers::Remove(const HttpRequestContext& request,
                                   HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto comment_id = PathId(request, "comment_id");
  if (!comment_id.ok()) return Status::Err(comment_id.error());
  const Status deleted = delete_comment_.Execute(comment_id.value(), request.user_id.value());
  if (!deleted.ok()) return deleted;
  JsonObject data;
  return Success(data, request, response);
}

Status InteractionHandlers::Like(const HttpRequestContext& request, HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto result = like_note_.Execute(note_id.value(), request.user_id.value());
  if (!result.ok()) return Status::Err(result.error());
  return Success(LikeJson(result.value()), request, response);
}

Status InteractionHandlers::Unlike(const HttpRequestContext& request,
                                   HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto result = unlike_note_.Execute(note_id.value(), request.user_id.value());
  if (!result.ok()) return Status::Err(result.error());
  return Success(LikeJson(result.value()), request, response);
}

Status InteractionHandlers::Summary(const HttpRequestContext& request,
                                    HttpResponse& response) const {
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto summary = summary_.Execute(note_id.value());
  if (!summary.ok()) return Status::Err(summary.error());
  return Success(SummaryJson(summary.value()), request, response);
}

Status InteractionHandlers::LikeState(const HttpRequestContext& request,
                                      HttpResponse& response) const {
  if (!request.user_id.has_value()) return Status::Err(Unauthenticated());
  auto note_id = PathId(request, "note_id");
  if (!note_id.ok()) return Status::Err(note_id.error());
  auto state = like_state_.Execute(note_id.value(), request.user_id.value());
  if (!state.ok()) return Status::Err(state.error());
  return Success(LikeStateJson(state.value()), request, response);
}

}  // namespace interaction
}  // namespace imagenote
