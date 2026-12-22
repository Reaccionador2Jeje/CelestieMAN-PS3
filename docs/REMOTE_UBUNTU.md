# Remote Ubuntu Runtime

CelestieMan MOD on the PS3 is a controller, not a Linux host. Ubuntu runs on a separate Ubuntu machine or server. The PS3 communicates with the Ubuntu Agent over an authenticated HTTPS API.

## Components

- **PS3 client:** CelestieMan interface, remote connection settings and status view.
- **Ubuntu Agent:** a small Python 3 service installed on the Ubuntu machine.
- **HTTPS reverse proxy:** terminates TLS and forwards requests to the agent's loopback listener.
- **API contract:** versioned JSON endpoints under /v1.

The first server milestone is deliberately read-only. It reports machine, storage, memory and uptime information. It does not expose a shell, accept arbitrary commands, install packages, or change server configuration.

## API v1

All endpoints require an Authorization: Bearer token header.

| Method | Path | Purpose |
|---|---|---|
| GET | /v1/health | Agent availability and version |
| GET | /v1/status | System, storage, memory and uptime |
| POST | /v1/actions | Run one allowlisted diagnostic |

Example action body: {"action":"storage"}

Allowed actions: system_info, storage, memory, uptime.

Unknown routes and actions are rejected. Request bodies are limited to 4 KiB. Responses use Cache-Control: no-store. The bearer token is compared in constant time and is never included in logs.

## Install on Ubuntu

Copy remote/agent.py to /opt/celestieman-agent/agent.py, create a dedicated unprivileged service account, and install the environment file:

    sudo useradd --system --no-create-home --shell /usr/sbin/nologin celestie-agent
    sudo install -d -o root -g root -m 0755 /opt/celestieman-agent
    sudo install -o root -g root -m 0644 remote/agent.py /opt/celestieman-agent/agent.py
    sudo install -o root -g root -m 0600 remote/agent.env.example /etc/celestieman-agent.env

Edit /etc/celestieman-agent.env and replace the example token with a unique random secret. Keep the listener on 127.0.0.1. Install the systemd unit from remote/celestieman-agent.service, then enable it:

    sudo install -o root -g root -m 0644 remote/celestieman-agent.service /etc/systemd/system/celestieman-agent.service
    sudo systemctl daemon-reload
    sudo systemctl enable --now celestieman-agent
    sudo systemctl status celestieman-agent

## HTTPS and network boundary

Put a maintained HTTPS reverse proxy in front of 127.0.0.1:8765, using a valid certificate. The proxy should forward only /v1/ routes. Do not bind the Python agent to a public interface and do not expose port 8765 directly to the Internet. The PS3 client must reject non-HTTPS server URLs in production.

The PS3 and server must have network connectivity. Do not put the bearer token in screenshots, repository files, public issue reports or source code.

## Development status and limitations

- Ubuntu Agent API v1: implemented in Python standard library.
- Agent unit tests: python3 -m unittest discover -s remote -p 'test_*.py'.
- systemd deployment unit: included.
- PS3 network transport and TLS certificate validation: not implemented yet.
- PS3 UI connection form, token storage and live status page: next client milestone.
- Remote interactive shell, arbitrary process control and package installation: intentionally not part of this read-only first release.

PSL1GHT documentation describes Berkeley sockets and PS3-side HTTP/SSL libraries, but the exact transport must be implemented against the installed SDK headers and tested on hardware before being advertised as working.


## PS3 client protocol core

The portable C++ client is in \`include/celestie/remote_client.hpp\` and
\`source/remote/remote_client.cpp\`. It defines a transport interface so the
protocol logic is independent from the eventual PS3 networking backend.

The client:
- Accepts HTTPS origins only (no embedded credentials, fragments, whitespace or extra paths).
- Requires a bearer token of at least 32 characters.
- Checks \`/v1/health\` and then \`/v1/status\`.
- Distinguishes invalid configuration, transport failure, rejected credentials
  and server errors.
- Does not print or include the bearer token in status messages.

A fake transport test suite runs with \`make remote-test\`. These tests validate
the protocol state machine, not real network connectivity or TLS.

### Still required for PS3

A production transport adapter must be implemented using the exact networking
and TLS APIs available in the configured PSL1GHT/PS3 toolchain. It must validate
the server certificate and hostname, reject redirects to non-HTTPS URLs, apply
connection/read timeouts, cap response sizes, and avoid logging credentials.
The host fake transport is not a substitute for that adapter. The UI does not
yet establish a live connection.
