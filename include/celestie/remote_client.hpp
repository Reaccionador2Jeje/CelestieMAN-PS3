#ifndef CELESTIE_REMOTE_CLIENT_HPP
#define CELESTIE_REMOTE_CLIENT_HPP

#include <string>

namespace celestie {

struct RemoteHttpResponse {
    int status_code;
    std::string body;
    RemoteHttpResponse() : status_code(0), body() {}
    RemoteHttpResponse(int code, const std::string& value) : status_code(code), body(value) {}
};

class RemoteTransport {
public:
    virtual ~RemoteTransport() {}
    virtual bool get(const std::string& url, const std::string& bearer_token,
                     RemoteHttpResponse& response, std::string* error) = 0;
};

enum class RemoteConnectionState {
    Disconnected,
    Connected,
    Unauthorized,
    ServerError,
    TransportError,
    InvalidConfiguration
};

struct RemoteSnapshot {
    RemoteConnectionState state;
    int http_status;
    std::string health_json;
    std::string status_json;
    std::string message;
    RemoteSnapshot() : state(RemoteConnectionState::Disconnected), http_status(0) {}
};

class RemoteUbuntuClient {
public:
    RemoteUbuntuClient(RemoteTransport& transport, const std::string& base_url,
                       const std::string& bearer_token);
    bool configuration_valid(std::string* reason = 0) const;
    RemoteSnapshot check_connection();
    const std::string& base_url() const;
private:
    RemoteTransport& transport_;
    std::string base_url_;
    std::string token_;
    bool request(const std::string& path, RemoteHttpResponse& response,
                 std::string& error);
};

const char* remote_state_name(RemoteConnectionState state);

} // namespace celestie
#endif
