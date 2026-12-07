#ifndef IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_AUTH_MIDDLEWARE_H_
#define IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_AUTH_MIDDLEWARE_H_

#include "delivery/http/gateway_core.h"
#include "modules/identity/application/authenticate_session.h"

namespace imagenote {
namespace identity {

// Extracts Authorization: Bearer <token>, validates the session and fills
// user_id/session_id on the request. Errors are safe to return to clients.
AuthMiddleware MakeAuthMiddleware(AuthenticateSession& authenticate);

}  // namespace identity
}  // namespace imagenote

#endif  // IMAGENOTE_MODULES_IDENTITY_DELIVERY_HTTP_AUTH_MIDDLEWARE_H_
