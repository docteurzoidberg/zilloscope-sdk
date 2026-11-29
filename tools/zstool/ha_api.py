"""Home Assistant's API with a long-lived access token (ZS_HA_TOKEN in .env, only if the user accepted it in /setup):
the version of the card's dashboard resource, and the Zilloscope Cast add-on (information, options, restart,
rebuild, update, log). Standard library only: the WebSocket API by a small client of its own, the REST API by
urllib. Without a token, the tools say what to do by hand in Home Assistant (see the documentation).

Every call that changes something in Home Assistant is visible there: the tools make one only when asked to."""
import base64
import json
import os
import socket
import struct
import urllib.parse
import urllib.request

from . import env

PORT = 8123
ADDON = "local_zilloscope_cast"
CARD_RESOURCE = "/local/zilloscope/zilloscope-card.js"


class NoToken(SystemExit):
    pass


def base_url() -> str:
    return f"http://{env.require('ZS_HA_HOST')}:{PORT}"


def token() -> str:
    value = env.get("ZS_HA_TOKEN")
    if not value:
        raise NoToken("ZS_HA_TOKEN is not set: no Home Assistant API (see .env.example); do it by hand in Home "
                      "Assistant, as the documentation describes")
    return value


def rest(path: str, method: str = "GET", data=None, timeout: float = 30) -> bytes:
    """A call of the REST API; its body."""
    body = json.dumps(data).encode() if data is not None else None
    request = urllib.request.Request(base_url() + path, data=body, method=method,
                                     headers={"Authorization": f"Bearer {token()}",
                                              "Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=timeout) as response:
        return response.read()


class WebSocket:
    """A minimal WebSocket client (RFC 6455), enough for Home Assistant's API: text frames, fragments, ping."""

    def __init__(self, url: str, timeout: float = 30):
        parts = urllib.parse.urlsplit(url)
        self.sock = socket.create_connection((parts.hostname, parts.port or 80), timeout=timeout)
        key = base64.b64encode(os.urandom(16)).decode()
        self.sock.sendall((f"GET {parts.path} HTTP/1.1\r\nHost: {parts.netloc}\r\nUpgrade: websocket\r\n"
                           f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n")
                          .encode())
        response = b""
        while b"\r\n\r\n" not in response:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise ConnectionError("WebSocket: connection closed during the handshake")
            response += chunk
        head, self.buffer = response.split(b"\r\n\r\n", 1)
        if not head.startswith(b"HTTP/1.1 101"):
            raise ConnectionError(f"WebSocket: {head.splitlines()[0].decode(errors='replace')}")

    def _read(self, size: int) -> bytes:
        while len(self.buffer) < size:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise ConnectionError("WebSocket: connection closed")
            self.buffer += chunk
        data, self.buffer = self.buffer[:size], self.buffer[size:]
        return data

    def _send_frame(self, opcode: int, payload: bytes) -> None:
        header = bytes([0x80 | opcode])
        size = len(payload)
        if size < 126:
            header += bytes([0x80 | size])
        elif size < 1 << 16:
            header += bytes([0x80 | 126]) + struct.pack(">H", size)
        else:
            header += bytes([0x80 | 127]) + struct.pack(">Q", size)
        mask = os.urandom(4)
        self.sock.sendall(header + mask + bytes(byte ^ mask[i % 4] for i, byte in enumerate(payload)))

    def send(self, message: dict) -> None:
        self._send_frame(0x1, json.dumps(message).encode())

    def receive(self) -> dict:
        message = b""
        while True:
            first, second = self._read(2)
            opcode, size = first & 0x0F, second & 0x7F
            if size == 126:
                size = struct.unpack(">H", self._read(2))[0]
            elif size == 127:
                size = struct.unpack(">Q", self._read(8))[0]
            mask = self._read(4) if second & 0x80 else None
            payload = self._read(size)
            if mask:
                payload = bytes(byte ^ mask[i % 4] for i, byte in enumerate(payload))
            if opcode == 0x9:  # ping
                self._send_frame(0xA, payload)
            elif opcode == 0x8:
                raise ConnectionError("WebSocket: closed by Home Assistant")
            elif opcode in (0x0, 0x1, 0x2):
                message += payload
                if first & 0x80:
                    return json.loads(message)

    def close(self) -> None:
        try:
            self._send_frame(0x8, b"")
        finally:
            self.sock.close()


class Session:
    """Home Assistant's WebSocket API, authenticated with the token."""

    def __init__(self, timeout: float = 30):
        self.ws = WebSocket(base_url().replace("http", "ws", 1) + "/api/websocket", timeout)
        self.ws.receive()  # auth_required
        self.ws.send({"type": "auth", "access_token": token()})
        answer = self.ws.receive()
        if answer.get("type") != "auth_ok":
            raise SystemExit(f"Home Assistant refused the token (ZS_HA_TOKEN): {answer.get('message', answer)}")
        self.id = 0

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.ws.close()

    def call(self, message: dict):
        self.id += 1
        self.ws.send({"id": self.id, **message})
        while True:
            answer = self.ws.receive()
            if answer.get("id") == self.id and answer.get("type") == "result":
                if not answer.get("success"):
                    error = answer.get("error", {})
                    raise SystemExit(f"Home Assistant: {message['type']}: {error.get('message', error)}")
                return answer.get("result")

    def supervisor(self, endpoint: str, method: str = "get", data=None, timeout: int | None = None):
        message = {"type": "supervisor/api", "endpoint": endpoint, "method": method}
        if data is not None:
            message["data"] = data
        if timeout is not None:
            message["timeout"] = timeout
        return self.call(message)


# ---- the card's resource


def card_resource(session: Session) -> dict | None:
    """The dashboard resource of the card (/local/zilloscope/zilloscope-card.js?v=<n>), or None."""
    for resource in session.call({"type": "lovelace/resources"}):
        if resource["url"].split("?")[0] == CARD_RESOURCE:
            return resource
    return None


def resource_version(url: str) -> int:
    query = urllib.parse.parse_qs(urllib.parse.urlsplit(url).query)
    try:
        return int(query.get("v", ["0"])[0])
    except ValueError:
        return 0


def bump_card_resource(session: Session) -> str:
    """Raises the version of the card's resource; its new URL."""
    resource = card_resource(session)
    if resource is None:
        raise SystemExit(f"no dashboard resource {CARD_RESOURCE}: add it once by hand (see the documentation)")
    url = f"{CARD_RESOURCE}?v={resource_version(resource['url']) + 1}"
    session.call({"type": "lovelace/resources/update", "resource_id": resource["id"], "res_type": resource["type"],
                  "url": url})
    return url


# ---- the add-on


def addon_logs(lines: int = 15) -> list:
    text = rest(f"/api/hassio/addons/{ADDON}/logs").decode("utf-8", errors="replace")
    return text.strip().splitlines()[-lines:]


def update_entity() -> str | None:
    """The add-on's update entity (its name follows Home Assistant's language)."""
    for state in json.loads(rest("/api/states")):
        if state["entity_id"].startswith("update.") and "zilloscope_cast" in state["entity_id"]:
            return state["entity_id"]
    return None
