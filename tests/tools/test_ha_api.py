"""Unit tests of Home Assistant's API client (tools/zstool/ha_api.py), without Home Assistant:

    python3 -m unittest discover -s tests/tools
"""
import json
import socket
import struct
import sys
import unittest
from pathlib import Path
from unittest import mock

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


if __name__ == "__main__":
    unittest.main()
