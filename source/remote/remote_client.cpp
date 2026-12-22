#include "celestie/remote_client.hpp"

namespace celestie {
namespace {
bool contains_forbidden_url_char(const std::string& value) {
    for (std::string::size_type i = 0; i < value.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (c <= 0x20 || c == 0x7f || c == '\\' || c == '@' || c == '#')
            return true;
    }
    return false;
}
}

RemoteUbuntuClient::RemoteUbuntuClient(RemoteTransport& transport,
                                       const std::string& base_url,
                                       const std::string& bearer_token)
    : transport_(transport), base_url_(base_url), token_(bearer_token) {
    while (!base_url_.empty() && base_url_[base_url_.size() - 1] == '/')
        base_url_.erase(base_url_.size() - 1);
}

bool RemoteUbuntuClient::configuration_valid(std::string* reason) const {
    const std::string prefix("https://");
    if (base_url_.compare(0, prefix.size(), prefix) != 0) {
        if (reason) *reason = "La direccion del servidor debe comenzar con https://";
        return false;
    }
    if (base_url_.size() <= prefix.size() ||
        contains_forbidden_url_char(base_url_) ||
        base_url_.find('/', prefix.size()) != std::string::npos) {
        if (reason) *reason = "La direccion HTTPS no es valida; usa un host sin rutas adicionales";
        return false;
    }
    if (token_.size() < 32) {
        if (reason) *reason = "El token debe tener al menos 32 caracteres";
        return false;
    }
    if (reason) reason->clear();
    return true;
}

bool RemoteUbuntuClient::request(const std::string& path,
                                 RemoteHttpResponse& response,
                                 std::string& error) {
    if (!transport_.get(base_url_ + path, token_, response, &error)) {
        if (error.empty()) error = "No se pudo completar la solicitud HTTPS";
        return false;
    }
    return true;
}

RemoteSnapshot RemoteUbuntuClient::check_connection() {
    RemoteSnapshot result;
    std::string reason;
    if (!configuration_valid(&reason)) {
        result.state = RemoteConnectionState::InvalidConfiguration;
        result.message = reason;
        return result;
    }

    RemoteHttpResponse health;
    if (!request("/v1/health", health, reason)) {
        result.state = RemoteConnectionState::TransportError;
        result.message = reason;
        return result;
    }
    result.http_status = health.status_code;
    if (health.status_code == 401 || health.status_code == 403) {
        result.state = RemoteConnectionState::Unauthorized;
        result.message = "El servidor rechazo las credenciales";
        return result;
    }
    if (health.status_code < 200 || health.status_code >= 300) {
        result.state = RemoteConnectionState::ServerError;
        result.message = "El endpoint de salud devolvio HTTP " +
                         std::to_string(health.status_code);
        return result;
    }
    result.health_json = health.body;

    RemoteHttpResponse status;
    if (!request("/v1/status", status, reason)) {
        result.state = RemoteConnectionState::TransportError;
        result.message = reason;
        return result;
    }
    result.http_status = status.status_code;
    if (status.status_code == 401 || status.status_code == 403) {
        result.state = RemoteConnectionState::Unauthorized;
        result.message = "El servidor rechazo las credenciales";
        return result;
    }
    if (status.status_code < 200 || status.status_code >= 300) {
        result.state = RemoteConnectionState::ServerError;
        result.message = "El endpoint de estado devolvio HTTP " +
                         std::to_string(status.status_code);
        return result;
    }
    result.status_json = status.body;
    result.state = RemoteConnectionState::Connected;
    result.message = "Conexion HTTPS establecida; diagnosticos recibidos";
    return result;
}

const std::string& RemoteUbuntuClient::base_url() const { return base_url_; }

const char* remote_state_name(RemoteConnectionState state) {
    switch (state) {
        case RemoteConnectionState::Disconnected: return "Desconectado";
        case RemoteConnectionState::Connected: return "Conectado";
        case RemoteConnectionState::Unauthorized: return "Credenciales rechazadas";
        case RemoteConnectionState::ServerError: return "Error del servidor";
        case RemoteConnectionState::TransportError: return "Error de transporte";
        case RemoteConnectionState::InvalidConfiguration: return "Configuracion invalida";
    }
    return "Estado desconocido";
}
} // namespace celestie
