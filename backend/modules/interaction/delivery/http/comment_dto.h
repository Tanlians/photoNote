#ifndef IMAGENOTE_MODULES_INTERACTION_DELIVERY_HTTP_COMMENT_DTO_H_
#define IMAGENOTE_MODULES_INTERACTION_DELIVERY_HTTP_COMMENT_DTO_H_

#include <cstddef>
#include <string>
#include <vector>

#include "delivery/http/http_request.h"
#include "delivery/http/json_object.h"
#include "modules/interaction/application/get_interaction_summary.h"
#include "modules/interaction/application/get_like_state.h"
#include "modules/interaction/application/like_note.h"
#include "modules/interaction/domain/comment.h"
#include "shared/result.h"

namespace imagenote {
namespace interaction {

struct CommentContentDto {
  std::string content;
};

Result<CommentContentDto> ParseCommentContent(const HttpRequestContext& request);
Result<std::size_t> ParseCommentLimit(const HttpRequestContext& request);
JsonObject CommentJson(const Comment& comment);
JsonObject CommentListJson(const std::vector<Comment>& comments);
JsonObject LikeJson(const LikeResult& result);
JsonObject SummaryJson(const InteractionSummary& summary);
JsonObject LikeStateJson(const LikeState& state);

}  // namespace interaction
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_INTERACTION_DELIVERY_HTTP_COMMENT_DTO_H_
