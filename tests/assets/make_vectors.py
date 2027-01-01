"""Writes vectors.txt: packs of assets written by components/zilloscope/assets.py, and the same ones damaged, with what
reading each must give.

    python3 tests/assets/make_vectors.py
"""
import importlib.util
from pathlib import Path
import struct

HERE = Path(__file__).resolve().parent
HEADER = 40  # the header's bytes, before the table
ENTRY = 32   # a section's line in the table: its name, 24 bytes, then its offset and its length

TITLE = """\
# The packs of assets (components/zilloscope/assets.h), read by tests/contracts_test.cpp natively and in WebAssembly, and
# by tests/registry/test_assets.py. Written by make_vectors.py with components/zilloscope/assets.py; edit the cases
# there, not here.
#
#   pack <bytes> <name> <digest> <section>@<offset>+<length>=<the section's bytes, - for none>...
#   refused <bytes> <result>      what open() answers, or check() when the structure holds
"""


def load_assets():
    spec = importlib.util.spec_from_file_location("zs_assets", HERE.parents[1] / "components" / "zilloscope" / "assets.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def vectors():
    assets = load_assets()
    lines = []

    def pack(comment, name, sections):
        data = assets.write(name, sections)
        words = []
        for index, section in enumerate(sorted(sections)):
            offset, length = struct.unpack_from("<II", data, HEADER + index * ENTRY + 24)
            words.append(f"{section}@{offset}+{length}={sections[section].hex() or '-'}")
        lines.extend([f"# {comment}", " ".join(["pack", data.hex(), name, f"{struct.unpack_from('<I', data, 8)[0]:08x}",
                                                 *words])])
        return data

    def refused(comment, data, result):
        lines.extend([f"# {comment}", f"refused {bytes(data).hex() or '-'} {result}"])

    def signed(data):
        """Its digest made right again: what is refused is the structure, not the digest."""
        data = bytearray(data)
        struct.pack_into("<I", data, 8, assets._fnv1a(data[12:]))
        return data

    def changed(offset, form, value):
        data = bytearray(whole)
        struct.pack_into(form, data, offset, value)
        return signed(data)

    pack("one section", "one", {"words": struct.pack("<3I", 1, 0x01020304, 0xFFFFFFFF)})
    pack("sections that end anywhere, each from a multiple of 4, in rising order whatever the order given", "several",
         {"b": bytes(range(5)), "a_1": b"\x07", "words_2": struct.pack("<I", 9), "a": b"\1\2\3\4"})
    pack("an empty section, at the end and before another", "gaps", {"a": b"", "b": b"\5", "c": b""})
    pack("the longest names", "n" * 23, {"s" * 23: b"\0"})
    whole = assets.write("whole", {"first": b"\1\2\3\4\5", "second": b"\6\7"})
    first, second = HEADER, HEADER + ENTRY

    refused("nothing", b"", "truncated")
    refused("another file", b"GIF89a" + bytes(60), "not_a_pack")
    refused("a later version of the format", b"ZSP2" + whole[4:], "not_a_pack")
    refused("the header cut", whole[:HEADER - 1], "truncated")
    refused("the last byte missing", whole[:-1], "truncated")
    refused("a byte too many", whole + b"\0", "corrupt")
    refused("no section", changed(12, "<H", 0), "corrupt")
    refused("more sections than its bytes can hold", changed(12, "<H", 200), "corrupt")
    refused("more sections than a pack has", changed(12, "<H", 257), "corrupt")
    refused("the reserved number used", changed(14, "<H", 1), "corrupt")
    refused("no name", changed(16, "<24s", b""), "corrupt")
    refused("a name with a capital", changed(16, "<24s", b"Whole"), "corrupt")
    refused("a name without its last zero", changed(16, "<24s", b"w" * 24), "corrupt")
    refused("something after a name's end", changed(16, "<24s", b"wh\0le"), "corrupt")
    refused("two sections of one name", changed(second, "<24s", b"first"), "corrupt")
    refused("sections out of order", changed(first, "<24s", b"third"), "corrupt")
    refused("a section on the table", changed(first + 24, "<I", HEADER + ENTRY), "corrupt")
    refused("a section not from a multiple of 4", changed(second + 24, "<I", 114), "corrupt")
    refused("a section on another", changed(second + 24, "<I", 104), "corrupt")
    refused("a section beyond the end", changed(second + 24, "<I", 4096), "corrupt")
    refused("a section longer than what is left", changed(second + 28, "<I", 3), "corrupt")
    refused("a length that wraps the offset", changed(second + 28, "<I", 0xFFFFFFF0), "corrupt")
    refused("a byte of a section changed", whole[:-1] + b"\0", "altered")
    refused("the digest changed", whole[:8] + bytes([whole[8] ^ 1]) + whole[9:], "altered")
    return TITLE + "\n" + "\n".join(lines) + "\n"


if __name__ == "__main__":
    (HERE / "vectors.txt").write_text(vectors(), encoding="utf-8")
