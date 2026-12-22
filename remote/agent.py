#!/usr/bin/env python3
"""CelestieMan Ubuntu Agent: read-only, allowlisted remote diagnostics."""
from __future__ import annotations
import hmac, json, os, platform, shutil, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any

VERSION = "0.1.0"
MAX_BODY = 4096
ALLOWED_ACTIONS = {"system_info", "storage", "memory", "uptime"}

def _read_meminfo() -> dict[str, int]:
    values: dict[str, int] = {}
    try:
        with open("/proc/meminfo", "r", encoding="ascii") as stream:
            for line in stream:
                key, _, remainder = line.partition(":")
                fields = remainder.strip().split()
                if fields and fields[0].isdigit():
                    values[key] = int(fields[0]) * 1024
    except OSError:
        pass
    return values

def _uptime_seconds() -> float | None:
    try:
        with open("/proc/uptime", "r", encoding="ascii") as stream:
            return float(stream.read().split()[0])
    except (OSError, ValueError, IndexError):
        return None

def system_info() -> dict[str, Any]:
    try:
        distro = platform.freedesktop_os_release().get("PRETTY_NAME", "Linux")
    except (AttributeError, OSError):
        distro = "Linux"
    return {"hostname": platform.node(), "distribution": distro,
            "kernel": platform.release(), "architecture": platform.machine(),
            "python": platform.python_version(), "cpu_count": os.cpu_count()}

def storage_info() -> dict[str, int]:
    usage = shutil.disk_usage("/")
    return {"total_bytes": usage.total, "used_bytes": usage.used, "free_bytes": usage.free}

def memory_info() -> dict[str, int | None]:
    values = _read_meminfo()
    total, available = values.get("MemTotal"), values.get("MemAvailable")
    return {"total_bytes": total, "available_bytes": available,
            "used_bytes": total - available if total is not None and available is not None else None}

def collect_status() -> dict[str, Any]:
    return {"agent_version": VERSION, "system": system_info(), "storage": storage_info(),
            "memory": memory_info(), "uptime_seconds": _uptime_seconds(),
            "server_time_unix": int(time.time())}

def perform_action(action: str) -> dict[str, Any]:
    """Run a fixed diagnostic; never accepts shell commands or arguments."""
    if action not in ALLOWED_ACTIONS:
        raise ValueError("unsupported action")
    if action == "system_info": return system_info()
    if action == "storage": return storage_info()
    if action == "memory": return memory_info()
    return {"uptime_seconds": _uptime_seconds()}

class AgentHandler(BaseHTTPRequestHandler):
    server_version = "CelestieManAgent/" + VERSION
    sys_version = ""
    def log_message(self, fmt: str, *args: Any) -> None:
        super().log_message(fmt, *args)
    def _json(self, status: int, payload: dict[str, Any]) -> None:
        body = json.dumps(payload, separators=(",", ":"), ensure_ascii=True).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)
    def _authorized(self) -> bool:
        expected = self.server.agent_token
        supplied = self.headers.get("Authorization", "")
        prefix = "Bearer "
        return supplied.startswith(prefix) and hmac.compare_digest(supplied[len(prefix):], expected)
    def _body(self) -> dict[str, Any] | None:
        raw_length = self.headers.get("Content-Length", "")
        if not raw_length.isdigit():
            self._json(411, {"error": "content_length_required"}); return None
        length = int(raw_length)
        if length < 1 or length > MAX_BODY:
            self._json(413, {"error": "request_body_size_invalid"}); return None
        try:
            parsed = json.loads(self.rfile.read(length).decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            self._json(400, {"error": "invalid_json"}); return None
        if not isinstance(parsed, dict):
            self._json(400, {"error": "json_object_required"}); return None
        return parsed
    def do_GET(self) -> None:
        if not self._authorized():
            self._json(401, {"error": "unauthorized"}); return
        if self.path == "/v1/health":
            self._json(200, {"ok": True, "agent_version": VERSION})
        elif self.path == "/v1/status":
            self._json(200, collect_status())
        else:
            self._json(404, {"error": "not_found"})
    def do_POST(self) -> None:
        if not self._authorized():
            self._json(401, {"error": "unauthorized"}); return
        if self.path != "/v1/actions":
            self._json(404, {"error": "not_found"}); return
        payload = self._body()
        if payload is None: return
        action = payload.get("action")
        if not isinstance(action, str) or action not in ALLOWED_ACTIONS:
            self._json(400, {"error": "unsupported_action", "allowed_actions": sorted(ALLOWED_ACTIONS)})
            return
        self._json(200, {"action": action, "result": perform_action(action)})

class AgentServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True
    def __init__(self, address: tuple[str, int], token: str):
        super().__init__(address, AgentHandler)
        self.agent_token = token

def main() -> int:
    token = os.environ.get("CELESTIE_AGENT_TOKEN", "")
    if len(token) < 32:
        raise SystemExit("CELESTIE_AGENT_TOKEN must contain at least 32 characters")
    host = os.environ.get("CELESTIE_AGENT_HOST", "127.0.0.1")
    port = int(os.environ.get("CELESTIE_AGENT_PORT", "8765"))
    if not 1 <= port <= 65535:
        raise SystemExit("CELESTIE_AGENT_PORT must be between 1 and 65535")
    server = AgentServer((host, port), token)
    print(f"CelestieMan Ubuntu Agent {VERSION} listening on {host}:{port}", flush=True)
    print("Expose it only through an HTTPS reverse proxy; do not publish this port directly.", flush=True)
    try:
        server.serve_forever(poll_interval=0.5)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
