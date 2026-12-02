"""A minimal WebSocket client (RFC 6455), standard library only: JSON text messages, fragments, ping. It serves Home
Assistant's API (zstool.ha_api) and the simulator's page (tools/simulator.py status), so that this machine needs
no Node for either."""
import base64
import json
import os
import socket
import ssl
import struct
import urllib.parse


class WebSocket:
    def __init__(self, url: str, timeout: float = 30, context=None):
        """url: ws://... or wss://... (TLS, with context, an ssl.SSLContext; the default one when None)."""
        parts = urllib.parse.urlsplit(url)
        secure = parts.scheme == "wss"
        self.sock = socket.create_connection((parts.hostname, parts.port or (443 if secure else 80)), timeout=timeout)
        if secure:
            self.sock = (context or ssl.create_default_context()).wrap_socket(self.sock, server_hostname=parts.hostname)
        key = base64.b64encode(os.urandom(16)).decode()
        self.sock.sendall((f"GET {parts.path or '/'} HTTP/1.1\r\nHost: {parts.netloc}\r\nUpgrade: websocket\r\n"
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

    def message(self) -> tuple:
        """The next whole message: (text, payload), text False for a binary one."""
        data, text = b"", None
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
                raise ConnectionError("WebSocket: closed by the server")
            elif opcode in (0x0, 0x1, 0x2):
                if text is None:
                    text = opcode == 0x1
                data += payload
                if first & 0x80:
                    return text, data

    def receive(self) -> dict:
        """The next JSON text message; binary messages (the simulator's pixels) are skipped."""
        while True:
            text, data = self.message()
            if text:
                return json.loads(data)

    def close(self) -> None:
        try:
            self._send_frame(0x8, b"")
        except OSError:
            pass
        finally:
            self.sock.close()
