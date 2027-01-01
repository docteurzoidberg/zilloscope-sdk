"""Unit tests of the packs of assets sent to a display's memory card (tools/sd_assets.py, tools/zstool/card_files.py),
against a small display that keeps its card in a dict:

    python3 -m unittest discover -s tests/tools
"""
import contextlib
import http.server
import io
import json
import struct
import sys
import threading
import unittest
from pathlib import Path

from helpers import temporary_folder

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import sd_assets  # noqa: E402
from zstool import card_files  # noqa: E402

ASSETS = sd_assets.load_assets()
FOLDER = "/zilloscope/assets/"
NAMES = {number: name for name, number in card_files.OPS.items()}


class Display:
    """What card_http.h answers, for the packs: the calls it gets, in order, are in `calls`."""

    def __init__(self, expected):
        self.expected = {f"{FOLDER}{pack.file_name}": pack for pack in expected}
        self.files, self.part, self.calls = {}, b"", []
        self.cuts = 0      # slices to lose: the connection ends without an answer
        self.no_card = 0   # answers "no_card" so many times
        self.job = None
        display = self

        self.connections = 0

        class Handler(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"  # a connection is kept, as on the display

            def setup(self):
                super().setup()
                display.connections += 1

            def do_POST(self):
                body = self.rfile.read(int(self.headers["content-length"]))
                answer = display.answer(body) if self.path == card_files.URL else (404, {})
                if answer is None:
                    self.close_connection = True
                    return
                data = json.dumps(answer[1]).encode()
                self.send_response(answer[0])
                self.send_header("content-length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

            def log_message(self, *_):
                pass

        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        threading.Thread(target=self.server.serve_forever, args=(0.01,), daemon=True).start()
        self.address = f"127.0.0.1:{self.server.server_port}"

    def close(self):
        self.server.shutdown()
        self.server.server_close()

    def done(self, result):
        self.job = {"running": False, "result": result}
        return 200, {"result": "ok", "job": {"running": True, "result": "ok"}}

    def answer(self, body):
        op, _, _, size, offset, _ = struct.unpack_from("<BBIIII", body)
        length, = struct.unpack_from("<H", body, 18)
        path, data = body[20:20 + length].decode(), body[22 + length:]
        name = NAMES[op]
        self.calls.append(name)
        if self.no_card:
            self.no_card -= 1
            return 409, {"result": "no_card"}
        if name == "PACKS":
            return 200, {"result": "ok", "packs": [
                {"name": pack.name, "digest": pack.digest, "size": len(pack.data), "path": at, "there": at in self.files}
                for at, pack in self.expected.items()],
                "others": [{"path": at, "size": len(held)} for at, held in self.files.items() if at not in self.expected]}
        if name == "JOB":
            return 200, {"result": "ok", "job": self.job}
        if name == "REMOVE":
            del self.files[path]
            return self.done("ok")
        if name == "CHECK":
            return self.done("ok" if self.files[path] == self.expected[path].data else "damaged")
        if path not in self.expected or size != len(self.expected[path].data):
            return 409, {"result": "unexpected"}
        if name == "WRITE":
            if offset != len(self.part):
                return 409, {"result": "bad_offset"}
            if self.cuts:
                self.cuts -= 1
                self.part += data[:1000]
                return None
            self.part += data
        if name == "END":
            good, self.part = self.part, b""
            if good != self.expected[path].data:
                return self.done("damaged")
            self.files[path] = good
            return self.done("ok")
        return 200, {"result": "ok", "offset": len(self.part)}


def pack(name, size, seed=1):
    data = ASSETS.write(name, {"data": bytes((seed * i + (i >> 8)) & 0xFF for i in range(size))})
    return ASSETS.AssetFile(name, ASSETS.read(data).digest, data)


class SdAssets(unittest.TestCase):
    def setUp(self):
        self.one, self.two = pack("one", 300_000), pack("two", 500)
        self.folder = Path(temporary_folder())
        for file in (self.one, self.two, pack("one", 300_000, 3)):  # two versions of one, the same size
            (self.folder / file.file_name).write_bytes(file.data)
        self.display = Display([self.one, self.two])
        self.addCleanup(self.display.close)

    def bring(self, **options):
        card = card_files.CardFiles(self.display.address, timeout=5, pause=0.01)
        out = io.StringIO()
        with contextlib.closing(card), contextlib.redirect_stdout(out):
            complete = sd_assets.bring(card, sorted(self.folder.glob("*.zsp")), ASSETS, **options)
        return complete, out.getvalue()

    def held(self):
        return {at.removeprefix(FOLDER): data for at, data in self.display.files.items()}

    def test_call_is_the_shared_one(self):
        line = (ROOT / "tests/card-files/call.txt").read_text(encoding="utf-8").splitlines()[-1]
        call = card_files.encode_call(card_files.OPS["WRITE"], "/été/a.bin", "/b", 0x89ABCDEF, 300000, 262144, 5, True,
                                      b"\x01\x02\xff")
        self.assertEqual(call.hex(), line)

    def test_an_empty_card_is_filled(self):
        complete, _ = self.bring()
        self.assertTrue(complete)
        self.assertEqual(self.held(), {file.file_name: file.data for file in (self.one, self.two)})
        self.assertEqual(self.display.connections, 1)  # each new one makes the display's image stutter
        self.display.calls.clear()
        self.assertTrue(self.bring()[0])
        self.assertEqual(self.display.calls, ["PACKS"])  # nothing missing: nothing else asked

    def test_dry_run_sends_nothing(self):
        complete, out = self.bring(dry=True, remove_old=True)
        self.assertFalse(complete)
        self.assertEqual(self.display.calls, ["PACKS"])
        self.assertIn("293 KB to send", out)

    def test_goes_on_after_a_cut(self):
        self.display.cuts = 7  # more than the tries: each one brought something
        self.assertTrue(self.bring()[0])
        self.assertEqual(self.held()[self.one.file_name], self.one.data)

    def test_gives_up_when_nothing_passes(self):
        self.display.close()
        with self.assertRaises(card_files.CUT):
            self.bring()

    def test_damaged_is_sent_again(self):
        self.bring()
        self.display.files[FOLDER + self.two.file_name] = bytes(len(self.two.data))
        self.assertNotIn("damaged", self.bring()[1])  # only --check reads them
        self.assertTrue(self.bring(check=True)[0])
        self.assertEqual(self.held()[self.two.file_name], self.two.data)

    def test_damaged_on_its_way_is_an_error(self):
        self.display.expected[FOLDER + self.two.file_name] = self.two._replace(data=bytes(len(self.two.data)))
        with self.assertRaises(card_files.CardError) as error:
            self.bring()
        self.assertEqual(error.exception.result, "damaged")

    def test_old_ones_stay_unless_asked(self):
        old = FOLDER + "one-00000001.zsp"
        self.display.files[old] = b"old"
        self.assertIn("--remove-old", self.bring()[1])
        self.assertIn(old, self.display.files)
        self.bring(remove_old=True)
        self.assertNotIn(old, self.display.files)

    def test_a_version_this_machine_has_not(self):
        (self.folder / self.one.file_name).unlink()
        self.display.files[FOLDER + "one-00000001.zsp"] = b"old"
        complete, out = self.bring(remove_old=True)
        self.assertFalse(complete)
        self.assertIn(self.one.digest, out)
        self.assertEqual(set(self.held()), {self.two.file_name, "one-00000001.zsp"})  # the old one stays meanwhile

    def test_waits_for_the_card(self):
        self.display.no_card = 3
        with self.assertRaises(card_files.CardError):
            self.bring()
        self.assertTrue(self.bring(wait=5)[0])

    def test_the_components_packs_are_found(self):
        files = sd_assets.candidates(ROOT)
        source = ROOT / "tests/esphome/components/zilloscope_test_effect_mosaic/mosaic.zsp"
        self.assertIn(source, files)
        mosaic = ASSETS.load(source)
        wanted = {"name": "mosaic", "digest": mosaic.digest, "size": len(mosaic.data)}
        self.assertEqual(sd_assets.find_pack(wanted, files, ASSETS), mosaic.data)
        self.assertIsNone(sd_assets.find_pack({**wanted, "digest": "00000000"}, files, ASSETS))


if __name__ == "__main__":
    unittest.main()
