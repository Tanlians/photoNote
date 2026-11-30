#ifndef IMAGENOTE_DELIVERY_HTTP_HTTP_STATUS_H_
#define IMAGENOTE_DELIVERY_HTTP_HTTP_STATUS_H_

#include "shared/error.h"

namespace imagenote {

int HttpStatusFor(ErrorCode code);

}  // namespace imagenote

#endif  // IMAGENOTE_DELIVERY_HTTP_HTTP_STATUS_H_
