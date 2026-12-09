#ifndef IMAGENOTE_MODULES_NOTE_DELIVERY_HTTP_NOTE_HANDLERS_H_
#define IMAGENOTE_MODULES_NOTE_DELIVERY_HTTP_NOTE_HANDLERS_H_

#include "delivery/http/http_request.h"
#include "modules/note/application/create_note.h"
#include "modules/note/application/delete_note.h"
#include "modules/note/application/get_note.h"
#include "modules/note/application/list_notes.h"
#include "modules/note/application/list_rankings.h"
#include "modules/note/application/list_user_notes.h"
#include "modules/note/application/update_note.h"
#include "shared/result.h"

namespace imagenote {
namespace note {

class NoteHandlers {
 public:
  NoteHandlers(CreateNote& create, UpdateNote& update, DeleteNote& remove, GetNote& get,
               ListNotes& list, ListUserNotes& list_user, ListRankings& rankings);

  Status Create(const HttpRequestContext& request, HttpResponse& response) const;
  Status Update(const HttpRequestContext& request, HttpResponse& response) const;
  Status Delete(const HttpRequestContext& request, HttpResponse& response) const;
  Status Get(const HttpRequestContext& request, HttpResponse& response) const;
  Status List(const HttpRequestContext& request, HttpResponse& response) const;
  Status ListUser(const HttpRequestContext& request, HttpResponse& response) const;
  Status Rankings(const HttpRequestContext& request, HttpResponse& response) const;

 private:
  CreateNote& create_;
  UpdateNote& update_;
  DeleteNote& remove_;
  GetNote& get_;
  ListNotes& list_;
  ListUserNotes& list_user_;
  ListRankings& rankings_;
};

}  // namespace note
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_NOTE_DELIVERY_HTTP_NOTE_HANDLERS_H_
