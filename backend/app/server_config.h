#ifndef IMAGENOTE_APP_SERVER_CONFIG_H_
#define IMAGENOTE_APP_SERVER_CONFIG_H_

#include <brpc/server.h>

#include "platform/config/app_config.h"

namespace google {
namespace protobuf {
class Service;
}  // namespace protobuf
}  // namespace google

namespace imagenote {

// Applies ServerConfig to brpc::ServerOptions and the brpc global body limit.
void ConfigureServerOptions(const ServerConfig& config, google::protobuf::Service* master_service,
                            brpc::ServerOptions* options);

}  // namespace imagenote

#endif  // IMAGENOTE_APP_SERVER_CONFIG_H_
