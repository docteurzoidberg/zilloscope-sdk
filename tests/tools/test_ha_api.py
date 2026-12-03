"""Unit tests of Home Assistant's API client (tools/zstool/ha_api.py), without Home Assistant:

    python3 -m unittest discover -s tests/tools
"""
import http.server
import json
import shutil
import socket
import ssl
import struct
import subprocess
import sys
import threading
import unittest
import urllib.error
from pathlib import Path
from unittest import mock

from helpers import temporary_folder

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from zstool import ha_api  # noqa: E402


def frame(opcode: int, payload: bytes, final: bool = True) -> bytes:
    """A frame as a server sends it (not masked)."""
    head = bytes([(0x80 if final else 0) | opcode])
    if len(payload) < 126:
        return head + bytes([len(payload)]) + payload
    return head + bytes([126]) + struct.pack(">H", len(payload)) + payload


def unmask(data: bytes) -> tuple:
    """(opcode, payload) of one frame as the client sends it (masked)."""
    opcode, size = data[0] & 0x0F, data[1] & 0x7F
    offset = 2
    if size == 126:
        size, offset = struct.unpack(">H", data[2:4])[0], 4
    mask = data[offset:offset + 4]
    payload = data[offset + 4:offset + 4 + size]
    return opcode, bytes(byte ^ mask[i % 4] for i, byte in enumerate(payload))


class WebSocketFrames(unittest.TestCase):
    def setUp(self):
        self.client, self.server = socket.socketpair()
        self.ws = object.__new__(ha_api.WebSocket)
        self.ws.sock, self.ws.buffer = self.client, b""

    def tearDown(self):
        self.client.close()
        self.server.close()

    def test_send_is_masked_json(self):
        self.ws.send({"type": "auth", "access_token": "x" * 200})
        opcode, payload = unmask(self.server.recv(4096))
        self.assertEqual(opcode, 0x1)
        self.assertEqual(json.loads(payload)["access_token"], "x" * 200)

    def test_fragments_and_ping(self):
        message = json.dumps({"id": 1, "type": "result", "success": True, "result": list(range(100))}).encode()
        self.server.sendall(frame(0x9, b"hi") + frame(0x1, message[:50], final=False) + frame(0x0, message[50:]))
        self.assertEqual(self.ws.receive()["result"], list(range(100)))
        self.assertEqual(unmask(self.server.recv(4096)), (0xA, b"hi"))  # the pong

    def test_binary_messages_are_skipped(self):
        self.server.sendall(frame(0x2, b"\x00\x01pixels") + frame(0x1, b'{"t": "status"}'))
        self.assertEqual(self.ws.receive(), {"t": "status"})

    def test_closed(self):
        self.server.sendall(frame(0x8, b""))
        with self.assertRaises(ConnectionError):
            self.ws.receive()


class CardResource(unittest.TestCase):
    def test_version(self):
        self.assertEqual(ha_api.resource_version("/local/zilloscope/zilloscope-card.js?v=7"), 7)
        self.assertEqual(ha_api.resource_version("/local/zilloscope/zilloscope-card.js"), 0)

    def test_bump(self):
        session = mock.Mock()
        session.call.side_effect = [
            [{"id": "a", "type": "module", "url": "/local/other.js"},
             {"id": "b", "type": "module", "url": "/local/zilloscope/zilloscope-card.js?v=7"}],
            None]
        self.assertEqual(ha_api.bump_card_resource(session), "/local/zilloscope/zilloscope-card.js?v=8")
        self.assertEqual(session.call.call_args.args[0],
                         {"type": "lovelace/resources/update", "resource_id": "b", "res_type": "module",
                          "url": "/local/zilloscope/zilloscope-card.js?v=8"})


class Token(unittest.TestCase):
    def test_missing(self):
        with mock.patch.object(ha_api.env, "get", lambda key, default=None, **_: default):
            with self.assertRaises(ha_api.NoToken) as raised:
                ha_api.token()
        self.assertIn("by hand", str(raised.exception))


def settings(values):
    """A stand-in for zstool.env.get that knows only values."""
    return lambda key, default=None, **_: values.get(key) or default


class Address(unittest.TestCase):
    def test_default_and_url(self):
        with mock.patch.object(ha_api.env, "get", settings({"ZS_HA_HOST": "ha.lan"})), \
                mock.patch.object(ha_api.env, "require", lambda key, **_: "ha.lan"):
            self.assertEqual(ha_api.base_url(), "http://ha.lan:8123")
            self.assertIsNone(ha_api.tls(ha_api.base_url()))
        with mock.patch.object(ha_api.env, "get", settings({"ZS_HA_URL": "https://ha.example.org/"})):
            self.assertEqual(ha_api.base_url(), "https://ha.example.org")
            self.assertEqual(ha_api.origin_parts(ha_api.base_url()), ("ha.example.org", 443))
            self.assertIsNotNone(ha_api.tls(ha_api.base_url()))
        for wrong in ("ftp://ha", "https://ha/api", "ha.lan:8123"):
            with mock.patch.object(ha_api.env, "get", settings({"ZS_HA_URL": wrong})), self.assertRaises(SystemExit):
                ha_api.base_url()


@unittest.skipUnless(shutil.which("openssl"), "openssl makes the test certificate")
class OverTls(unittest.TestCase):
    """A Home Assistant behind TLS, with a certificate of its own authority (ZS_HA_CA): REST and WebSocket."""

    def setUp(self):
        folder = Path(temporary_folder())
        self.cert, key = folder / "cert.pem", folder / "key.pem"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj",
                        "/CN=localhost", "-addext", "subjectAltName=DNS:localhost", "-keyout", str(key), "-out",
                        str(self.cert)], check=True, capture_output=True)
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(self.cert, key)

        class Handler(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"  # as Home Assistant answers

            def do_GET(self):
                if self.headers.get("Upgrade") == "websocket":
                    self.send_response(101)
                    self.send_header("Upgrade", "websocket")
                    self.send_header("Connection", "Upgrade")
                    self.end_headers()
                    self.wfile.write(frame(0x1, json.dumps({"type": "auth_required"}).encode()))
                    self.wfile.flush()
                    return
                body = json.dumps({"auth": self.headers.get("Authorization")}).encode()
                self.send_response(200)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *_):
                pass

        self.server = http.server.HTTPServer(("127.0.0.1", 0), Handler)
        self.server.socket = context.wrap_socket(self.server.socket, server_side=True)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.url = f"https://localhost:{self.server.server_address[1]}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()

    def values(self, **extra):
        return settings({"ZS_HA_URL": self.url, "ZS_HA_TOKEN": "t0ken", **extra})

    def test_rest_and_websocket_with_the_authority(self):
        with mock.patch.object(ha_api.env, "get", self.values(ZS_HA_CA=str(self.cert))):
            self.assertEqual(json.loads(ha_api.rest("/api/")), {"auth": "Bearer t0ken"})
            url = ha_api.base_url()
            ws = ha_api.WebSocket(url.replace("http", "ws", 1) + "/api/websocket", 5, ha_api.tls(url))
            self.assertEqual(ws.receive(), {"type": "auth_required"})
            ws.sock.close()

    def test_unknown_authority_refused(self):
        with mock.patch.object(ha_api.env, "get", self.values()):
            with self.assertRaises(urllib.error.URLError):
                ha_api.rest("/api/")


if __name__ == "__main__":
    unittest.main()
