#include "app/server_config.h"

#include <brpc/protocol.h>

#include <cstdint>

namespace imagenote {

void ConfigureServerOptions(const ServerConfig& config, google::protobuf::Service* master_service,
                            brpc::ServerOptions* options) {
  options->http_master_service = master_service;
  options->internal_port = config.internal_port;
  options->num_threads = config.num_threads;
  options->max_concurrency = config.max_concurrency;
  options->idle_timeout_sec = config.idle_timeout_sec;
  options->pid_file = config.pid_file;
  options->has_builtin_services = true;

  // brpc's HTTP/JSON body limit is a process-global flag. Set it from the
  // validated configuration before Server::Start.
  brpc::FLAGS_max_body_size = static_cast<uint64_t>(config.max_body_size);
}

}  // namespace imagenote
