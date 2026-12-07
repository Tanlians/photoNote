#ifndef IMAGENOTE_MODULES_INTERACTION_DELIVERY_HTTP_INTERACTION_HANDLERS_H_
#define IMAGENOTE_MODULES_INTERACTION_DELIVERY_HTTP_INTERACTION_HANDLERS_H_

#include "delivery/http/http_request.h"
#include "modules/interaction/application/add_comment.h"
#include "modules/interaction/application/delete_comment.h"
#include "modules/interaction/application/get_interaction_summary.h"
#include "modules/interaction/application/get_like_state.h"
#include "modules/interaction/application/like_note.h"
#include "modules/interaction/application/list_comments.h"
#include "modules/interaction/application/unlike_note.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

class InteractionHandlers {
 public:
  InteractionHandlers(AddComment& add_comment, ListComments& list_comments,
                      DeleteComment& delete_comment, LikeNote& like_note, UnlikeNote& unlike_note,
                      GetInteractionSummary& summary, GetLikeState& like_state);

  Status List(const HttpRequestContext& request, HttpResponse& response) const;
  Status Add(const HttpRequestContext& request, HttpResponse& response) const;
  Status Remove(const HttpRequestContext& request, HttpResponse& response) const;
  Status Like(const HttpRequestContext& request, HttpResponse& response) const;
  Status Unlike(const HttpRequestContext& request, HttpResponse& response) const;
  Status Summary(const HttpRequestContext& request, HttpResponse& response) const;
  Status LikeState(const HttpRequestContext& request, HttpResponse& response) const;

 private:
  AddComment& add_comment_;
  ListComments& list_comments_;
  DeleteComment& delete_comment_;
  LikeNote& like_note_;
  UnlikeNote& unlike_note_;
  GetInteractionSummary& summary_;
  GetLikeState& like_state_;
};

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_DELIVERY_HTTP_INTERACTION_HANDLERS_H_
