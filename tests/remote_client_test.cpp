#include "celestie/remote_client.hpp"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

class FakeTransport : public celestie::RemoteTransport {
public:
    std::vector<celestie::RemoteHttpResponse> replies;
    std::vector<std::string> urls;
    std::vector<std::string> tokens;
    bool fail;
    FakeTransport() : fail(false) {}
    bool get(const std::string& url, const std::string& token,
             celestie::RemoteHttpResponse& response, std::string* error) {
        urls.push_back(url);
        tokens.push_back(token);
        if (fail) {
            if (error) *error = "network unavailable";
            return false;
        }
        assert(!replies.empty());
        response = replies.front();
        replies.erase(replies.begin());
        return true;
    }
};

int main() {
    const std::string token(40, 't');
    FakeTransport transport;
    transport.replies.push_back(celestie::RemoteHttpResponse(200, "{\"ok\":true}"));
    transport.replies.push_back(celestie::RemoteHttpResponse(200, "{\"system\":{}}"));
    celestie::RemoteUbuntuClient client(transport, "https://ubuntu.example.test/", token);
    assert(client.configuration_valid());
    assert(client.base_url() == "https://ubuntu.example.test");
    celestie::RemoteSnapshot connected = client.check_connection();
    assert(connected.state == celestie::RemoteConnectionState::Connected);
    assert(transport.urls.size() == 2);
    assert(transport.urls[0] == "https://ubuntu.example.test/v1/health");
    assert(transport.urls[1] == "https://ubuntu.example.test/v1/status");
    assert(transport.tokens[0] == token);

    FakeTransport insecure_transport;
    celestie::RemoteUbuntuClient insecure(insecure_transport, "http://ubuntu.test", token);
    assert(insecure.check_connection().state == celestie::RemoteConnectionState::InvalidConfiguration);
    assert(insecure_transport.urls.empty());

    FakeTransport unauthorized_transport;
    unauthorized_transport.replies.push_back(celestie::RemoteHttpResponse(401, "{}"));
    celestie::RemoteUbuntuClient unauthorized(unauthorized_transport, "https://ubuntu.test", token);
    assert(unauthorized.check_connection().state == celestie::RemoteConnectionState::Unauthorized);

    FakeTransport failed_transport;
    failed_transport.fail = true;
    celestie::RemoteUbuntuClient failed(failed_transport, "https://ubuntu.test", token);
    assert(failed.check_connection().state == celestie::RemoteConnectionState::TransportError);

    std::cout << "remote client tests passed\n";
    return 0;
}
