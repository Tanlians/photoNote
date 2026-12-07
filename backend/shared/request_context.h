#ifndef IMAGENOTE_SHARED_REQUEST_CONTEXT_H_
#define IMAGENOTE_SHARED_REQUEST_CONTEXT_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace imagenote {

// Per-request metadata established by the delivery layer and passed into
// application use cases. Authentication is a later phase, so user_id is unset
// until then.
struct RequestContext {
  std::string request_id;
  std::optional<uint64_t> user_id;
  std::optional<uint64_t> session_id;
  std::string client_ip;
  std::chrono::system_clock::time_point started_at;
};

}  // namespace imagenote

#endif  // IMAGENOTE_SHARED_REQUEST_CONTEXT_H_
