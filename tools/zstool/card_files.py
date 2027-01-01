"""The memory card's files of a display, over HTTP (components/zilloscope_sd/card_http.h): what the tools need of it, the
packs of assets the display expects (`assets: sd`). The page's client, with every call, is web/common/card-files.ts.
Python's standard library alone."""
import http.client
import json
import struct
import time
import urllib.parse

from . import ROOT

URL = "/zilloscope/files"
_NUMBERS = json.loads((ROOT / "components/zilloscope_web/protocol.json").read_text(encoding="utf-8"))["files"]
OPS = _NUMBERS["ops"]
MAX_SLICE = _NUMBERS["max_slice"]
# The display restarts, its network is slow, its card's task has too much to do: the same call may pass later
CUT = (http.client.HTTPException, OSError)
LATER = ("busy", "no_answer")
AGAIN = ("PACKS", "JOB", "BEGIN", "CHECK")  # asked twice, they do no more than once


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
        self.host = urllib.parse.urlsplit(address if "://" in address else f"http://{address}").netloc
        self.timeout, self.pause, self.tries = timeout, pause, tries
        self.connection = None  # kept from a call to the next: a new one each time makes the display's image stutter

    def ask(self, op: str, **fields) -> dict:
        status, text = self._post(encode_call(OPS[op], **fields), op in AGAIN)
        try:
            answer = json.loads(text)
            result = answer["result"]
        except (ValueError, KeyError, TypeError):
            result = {401: "password", 404: "no_card_files"}.get(status, f"http_{status}")
        if status != 200:
            raise CardError(result)
        return answer

    def _post(self, body: bytes, again: bool) -> tuple:
        kept = self.connection is not None
        if not kept:
            self.connection = http.client.HTTPConnection(self.host, timeout=self.timeout)
        try:
            self.connection.request("POST", URL, body, {"Content-Type": "application/octet-stream"})
            answer = self.connection.getresponse()
            return answer.status, answer.read()
        except CUT as error:
            self.close()
            # The display closes a connection kept too long, when it has others to serve
            if kept and again and isinstance(error, (http.client.RemoteDisconnected, ConnectionError)):
                return self._post(body, False)
            raise

    def close(self) -> None:
        if self.connection is not None:
            self.connection.close()
            self.connection = None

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
