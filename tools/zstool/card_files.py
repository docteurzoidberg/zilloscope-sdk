"""The memory card's files of a display, over HTTP (components/zilloscope_sd/card_http.h): what the tools need of it, the
packs of assets the display expects (`assets: sd`). The page's client, with every call, is web/common/card-files.ts.
Python's standard library alone."""
import http.client
import json
import struct
import time
import urllib.error
import urllib.request

from . import ROOT

URL = "/zilloscope/files"
_NUMBERS = json.loads((ROOT / "components/zilloscope_web/protocol.json").read_text(encoding="utf-8"))["files"]
OPS = _NUMBERS["ops"]
MAX_SLICE = _NUMBERS["max_slice"]
# The display restarts, its network is slow, its card's task has too much to do: the same call may pass later
CUT = (urllib.error.URLError, http.client.HTTPException, ConnectionError, TimeoutError)
LATER = ("busy", "no_answer")


class CardError(Exception):
    """A call the display refused; result: why ("no_card", "unexpected", "damaged"...: card_result_name)."""

    def __init__(self, result: str):
        super().__init__(f"the memory card: {result}")
        self.result = result


def encode_call(op: int, path: str = "", to: str = "", token: int = 0, size: int = 0, offset: int = 0, length: int = 0,
                replace: bool = False, data: bytes = b"") -> bytes:
    """A call's body: its fields, then a slice's bytes."""
    body = struct.pack("<BBIIII", op, 1 if replace else 0, token, size, offset, length)
    for text in (path.encode(), to.encode()):
        body += struct.pack("<H", len(text)) + text
    return body + data


class CardFiles:
    def __init__(self, address: str, timeout: float = 30, pause: float = 2, tries: int = 5):
        """`address`: the display's page, "megazillo.local" or "localhost:8783"."""
        self.base = (address if "://" in address else f"http://{address}").rstrip("/")
        self.timeout, self.pause, self.tries = timeout, pause, tries

    def ask(self, op: str, **fields) -> dict:
        request = urllib.request.Request(self.base + URL, data=encode_call(OPS[op], **fields), method="POST",
                                         headers={"Content-Type": "application/octet-stream"})
        try:
            with urllib.request.urlopen(request, timeout=self.timeout) as answer:
                return json.loads(answer.read())
        except urllib.error.HTTPError as error:
            with error:
                text = error.read()
            try:
                result = json.loads(text)["result"]
            except (ValueError, KeyError, TypeError):
                result = {401: "password", 404: "no_card_files"}.get(error.code, f"http_{error.code}")
            raise CardError(result) from None

    def _job(self, op: str, **fields) -> None:
        """A call that the display goes on with by itself: until it is done."""
        job = self.ask(op, **fields).get("job")
        while job and job["running"]:
            time.sleep(min(0.2, self.pause))
            job = self.ask("JOB")["job"]
        if job and job["result"] != "ok":
            raise CardError(job["result"])

    def packs(self) -> tuple:
        """(the packs expected: name, digest, size, path, there; the files of no more use: path, size)."""
        answer = self.ask("PACKS")
        return answer["packs"], answer["others"]

    def check(self, path: str) -> None:
        """A pack that is there read by the display: CardError "damaged" when it is not the one expected."""
        self._job("CHECK", path=path)

    def remove(self, path: str) -> None:
        self._job("REMOVE", path=path)

    def send_pack(self, pack: dict, data: bytes, progress=None) -> None:
        """Sends a pack, which the display reads back before it is in its place. After a cut it goes on from what the
        card has; given up after `tries` without a byte more."""
        call = {"path": pack["path"], "token": int(pack["digest"], 16), "size": len(data), "replace": True}
        furthest, left = -1, self.tries
        while True:
            try:
                offset = self.ask("BEGIN", **call)["offset"]
                while True:
                    if offset > furthest:
                        furthest, left = offset, self.tries
                    if progress:
                        progress(offset, len(data))
                    if offset >= len(data):
                        break
                    offset = self.ask("WRITE", **call, offset=offset, data=data[offset:offset + MAX_SLICE])["offset"]
                return self._job("END", **call)
            except (CardError, *CUT) as error:
                left -= 1
                if left <= 0 or (isinstance(error, CardError) and error.result not in LATER):
                    raise
                time.sleep(self.pause)
