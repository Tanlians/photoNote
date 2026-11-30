#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <limits.h>
#include <sstream>
#include <string>

#include <gflags/gflags.h>
#include <butil/logging.h>
#include <brpc/server.h>
#include <sys/stat.h>

#include "demo.pb.h"

DEFINE_int32(port, 8080, "TCP port of the HTTP server");
DEFINE_string(root, "public", "Directory containing static frontend files");
DEFINE_int32(idle_timeout_s, -1, "Close idle connections after this many seconds");

namespace {

bool HasParentSegment(const std::string& path) {
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = path.find('/', start);
        if (end == std::string::npos) {
            end = path.size();
        }
        if (end - start == 2 && path[start] == '.' && path[start + 1] == '.') {
            return true;
        }
        if (end == path.size()) {
            break;
        }
        start = end + 1;
    }
    return false;
}

bool IsWithinRoot(const std::string& root, const std::string& target) {
    if (root == "/") {
        return !target.empty() && target[0] == '/';
    }
    if (target == root) {
        return true;
    }
    return target.size() > root.size() &&
           target.compare(0, root.size(), root) == 0 &&
           target[root.size()] == '/';
}

bool ReadFile(const std::string& path, std::string* content) {
    std::ifstream in(path.c_str(), std::ios::in | std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    *content = buffer.str();
    return in.good() || in.eof();
}

std::string LowerExtension(const std::string& path) {
    size_t dot = path.rfind('.');
    if (dot == std::string::npos) {
        return std::string();
    }
    std::string ext = path.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

const char* ContentTypeFor(const std::string& path) {
    const std::string ext = LowerExtension(path);
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".txt") return "text/plain; charset=utf-8";
    if (ext == ".xml") return "application/xml; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".gif") return "image/gif";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".woff") return "font/woff";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".ttf") return "font/ttf";
    if (ext == ".wasm") return "application/wasm";
    if (ext == ".pdf") return "application/pdf";
    return "application/octet-stream";
}

std::string JsonEscape(const std::string& input) {
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.reserve(input.size());
    for (unsigned char c : input) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out += kHex[c >> 4];
                out += kHex[c & 0x0f];
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    return out;
}

std::string CurrentTime() {
    std::time_t now = std::time(nullptr);
    std::tm local_tm;
    localtime_r(&now, &local_tm);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &local_tm);
    return std::string(buf);
}

void SendError(brpc::Controller* cntl, int status, const char* message) {
    cntl->http_response().set_status_code(status);
    cntl->http_response().set_content_type("text/plain; charset=utf-8");
    cntl->http_response().SetHeader("Cache-Control", "no-store");
    cntl->response_attachment().append(message);
}

class FrontendServiceImpl : public httpdemo::FrontendService {
public:
    explicit FrontendServiceImpl(const std::string& root) : _root(root) {}

    void default_method(google::protobuf::RpcController* cntl_base,
                        const httpdemo::HttpRequest*,
                        httpdemo::HttpResponse*,
                        google::protobuf::Closure* done) override {
        brpc::ClosureGuard done_guard(done);
        brpc::Controller* cntl = static_cast<brpc::Controller*>(cntl_base);

        const brpc::HttpMethod method = cntl->http_request().method();
        if (method != brpc::HTTP_METHOD_GET && method != brpc::HTTP_METHOD_HEAD) {
            SendError(cntl, 405, "Method Not Allowed");
            return;
        }

        const std::string& uri_path = cntl->http_request().uri().path();
        if (uri_path == "/api/hello") {
            const std::string* name = cntl->http_request().uri().GetQuery("name");
            const std::string who = (name != nullptr && !name->empty()) ? *name : "World";

            cntl->http_response().set_content_type("application/json; charset=utf-8");
            cntl->http_response().SetHeader("Cache-Control", "no-store");

            std::string body = "{\"message\":\"Hello, ";
            body += JsonEscape(who);
            body += "!\",\"server_time\":\"";
            body += CurrentTime();
            body += "\"}";
            cntl->response_attachment().append(body);
            return;
        }

        std::string relative = uri_path;
        while (!relative.empty() && relative[0] == '/') {
            relative.erase(relative.begin());
        }
        if (relative.find('\0') != std::string::npos || HasParentSegment(relative)) {
            SendError(cntl, 400, "Bad Request");
            return;
        }
        if (relative.empty()) {
            relative = "index.html";
        }

        const std::string target = _root + "/" + relative;
        char resolved[PATH_MAX];
        if (realpath(target.c_str(), resolved) == nullptr) {
            SendError(cntl, 404, "Not Found");
            return;
        }
        if (!IsWithinRoot(_root, resolved)) {
            SendError(cntl, 403, "Forbidden");
            return;
        }

        struct stat st;
        if (stat(resolved, &st) != 0) {
            SendError(cntl, 404, "Not Found");
            return;
        }
        if (S_ISDIR(st.st_mode)) {
            const std::string index = std::string(resolved) + "/index.html";
            if (realpath(index.c_str(), resolved) == nullptr ||
                !IsWithinRoot(_root, resolved) ||
                stat(resolved, &st) != 0 ||
                !S_ISREG(st.st_mode)) {
                SendError(cntl, 404, "Not Found");
                return;
            }
        } else if (!S_ISREG(st.st_mode)) {
            SendError(cntl, 403, "Forbidden");
            return;
        }

        std::string content;
        if (!ReadFile(resolved, &content)) {
            SendError(cntl, 500, "Internal Server Error");
            return;
        }

        cntl->http_response().set_content_type(ContentTypeFor(resolved));
        cntl->http_response().SetHeader("Cache-Control", "no-cache");
        cntl->response_attachment().append(content);
    }

private:
    std::string _root;
};

}  // namespace

int main(int argc, char* argv[]) {
    GFLAGS_NAMESPACE::ParseCommandLineFlags(&argc, &argv, true);

    char root[PATH_MAX];
    if (realpath(FLAGS_root.c_str(), root) == nullptr) {
        LOG(ERROR) << "Invalid --root=" << FLAGS_root << ": " << strerror(errno);
        return -1;
    }
    struct stat st;
    if (stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        LOG(ERROR) << "--root is not a directory: " << root;
        return -1;
    }

    brpc::Server server;
    brpc::ServerOptions options;
    options.idle_timeout_sec = FLAGS_idle_timeout_s;
    // http_master_service receives every HTTP request, including `/`, which
    // lets this demo serve its own index page instead of brpc's built-in one.
    // The server takes ownership of this object.
    options.http_master_service = new FrontendServiceImpl(root);
    if (server.Start(FLAGS_port, &options) != 0) {
        LOG(ERROR) << "Fail to start server on port " << FLAGS_port;
        return -1;
    }

    LOG(INFO) << "Serving " << root << " at http://0.0.0.0:" << FLAGS_port;
    server.RunUntilAskedToQuit();
    return 0;
}
