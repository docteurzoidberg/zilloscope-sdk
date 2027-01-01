"""The packs of assets (assets.h, which describes their bytes): the heavy data of a type, its pictures, its sceneries,
its tables, in one block the C++ reads in place. Written here, by the script that draws a type's assets, read back here
to be checked, and compiled in (load, source). Neither ESPHome nor anything else than Python's standard library: a
drawing script loads this file alone. One in another language runs it: assets.py <name> <file.zsp>, the sections on its
standard input as JSON, {section: base64}.

    data = assets.write("fighters", {"colors": bytes, "cells": bytes})
    pack = assets.read(data)        # AssetError if it is not a whole pack
    pack.name, pack.digest, pack.sections["colors"]
"""
import functools
import re
import struct
from pathlib import Path
from typing import NamedTuple

MAGIC = b"ZSP1"
ALIGNMENT = 4
NAME_SIZE = 24
MAX_SECTIONS = 256
_HEADER = struct.Struct(f"<4sIIHH{NAME_SIZE}s")
_ENTRY = struct.Struct(f"<{NAME_SIZE}sII")
_DIGESTED_FROM = 12  # after the magic, the size and the digest itself
_NAME = re.compile(rb"([a-z0-9_]+)\0+")


class AssetError(ValueError):
    """Bytes that are not a whole pack; result: why, as the C++ names it (asset_result_name)."""

    def __init__(self, result, message):
        super().__init__(message)
        self.result = result


class Pack(NamedTuple):
    name: str
    digest: str    # its identity, 8 hexadecimal digits
    sections: dict  # {name: bytes}


def _fnv1a(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return value


def _name_field(name):
    field = name.encode().ljust(NAME_SIZE, b"\0")
    if len(field) != NAME_SIZE or not _NAME.fullmatch(field):
        raise ValueError(f"'{name}': a name of a pack or of a section has 1 to {NAME_SIZE - 1} of a-z, 0-9 and _")
    return field


def _aligned(offset):
    return -(-offset // ALIGNMENT) * ALIGNMENT


def write(name, sections):
    """A pack's bytes, from its name and its sections ({name: bytes}, in any order)."""
    if not 1 <= len(sections) <= MAX_SECTIONS:
        raise ValueError(f"{name}: {len(sections)} sections, 1 to {MAX_SECTIONS} expected")
    table, body = b"", b""
    start = _HEADER.size + len(sections) * _ENTRY.size
    for section, data in sorted(sections.items()):
        body = body.ljust(_aligned(start + len(body)) - start, b"\0")
        table += _ENTRY.pack(_name_field(section), start + len(body), len(data))
        body += bytes(data)
    rest = struct.pack("<HH", len(sections), 0) + _name_field(name) + table + body
    return MAGIC + struct.pack("<II", _DIGESTED_FROM + len(rest), _fnv1a(rest)) + rest


def read(data):
    """The Pack of these bytes; AssetError when they are not a whole one, with the C++'s result."""
    def corrupt(what):
        return AssetError("corrupt", f"corrupt pack: {what}")

    def name_of(field):
        match = _NAME.fullmatch(field)
        if match is None:
            raise corrupt("a name that is not one")
        return match.group(1).decode()

    if len(data) < len(MAGIC):
        raise AssetError("truncated", "truncated pack")
    if data[:len(MAGIC)] != MAGIC:
        raise AssetError("not_a_pack", "not a pack of assets, or one of another version")
    if len(data) < _HEADER.size or len(data) < struct.unpack_from("<I", data, 4)[0]:
        raise AssetError("truncated", "truncated pack")
    _, size, digest, count, reserved, name = _HEADER.unpack_from(data)
    end = _HEADER.size + count * _ENTRY.size
    if size != len(data) or not 1 <= count <= MAX_SECTIONS or reserved != 0 or end > size:
        raise corrupt("a size that does not hold")
    name = name_of(name)
    sections = {}
    previous = ""
    for index in range(count):
        section, offset, length = _ENTRY.unpack_from(data, _HEADER.size + index * _ENTRY.size)
        section = name_of(section)
        if section <= previous or offset % ALIGNMENT or offset < end or offset + length > size:
            raise corrupt(f"section {section} out of its place")
        sections[section] = bytes(data[offset:offset + length])
        previous, end = section, offset + length
    if _fnv1a(data[_DIGESTED_FROM:]) != digest:
        raise AssetError("altered", f"pack {name}: its bytes are not those of its digest")
    return Pack(name, f"{digest:08x}", sections)


# ---- a display's packs, compiled in (registry.loaded_assets)

SUFFIX = ".zsp"


class AssetFile(NamedTuple):
    name: str
    digest: str
    data: bytes
    on_card: bool = False  # its bytes are not in the firmware: the display reads them from its memory card

    @property
    def file_name(self):
        """Its file on the card, and in the folders written to fill one (asset_files.h, asset_file)."""
        return f"{self.name}-{self.digest}{SUFFIX}"

    def identity(self):
        """What the display's fingerprint says of it: not where its bytes are."""
        return [self.name, self.digest, len(self.data)]


def load(path):
    """The AssetFile of a pack's file, every byte checked; OSError, or AssetError."""
    path = Path(path)
    stat = path.stat()
    return _load(path, stat.st_mtime_ns, stat.st_size)


@functools.lru_cache(maxsize=None)
def _load(path, _mtime, _size):
    data = path.read_bytes()
    pack = read(data)
    return AssetFile(pack.name, pack.digest, data)


def write_files(folder, files):
    """Makes `folder` hold these packs, by name and digest, and no other one."""
    folder = Path(folder)
    wanted = {file.file_name: file.data for file in files}
    for path in folder.glob(f"*{SUFFIX}"):
        if path.name not in wanted:
            path.unlink()
    for name, data in wanted.items():
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / name
        if not path.is_file() or path.read_bytes() != data:
            path.write_bytes(data)


def source(files, namespace="zilloscope_assets"):
    """C++ of the packs and of <namespace>::register_assets(Registry &): the same text for the device (a global of its
    main.cpp) and for the simulator and the mirrors (zilloscope_config.h). Without the bytes, only what the packs are, when
    ZILLOSCOPE_ASSETS_APART is defined: a mirror that asks for them (asset_loader.h). A pack on the card (on_card) is
    only expected, by all of them."""
    lines = ["// The packs of assets the display's types read (components/zilloscope/assets.py, assets.h).",
             f"namespace {namespace} {{"]
    calls = []
    for number, file in enumerate(files):
        expected = f'  registry.assets().expect("{file.name}", 0x{file.digest}, {len(file.data)});'
        if file.on_card:
            lines.append(f"// {file.name}: {len(file.data)} bytes, on the memory card")
            calls.append(expected)
            continue
        lines.append("#ifndef ZILLOSCOPE_ASSETS_APART")
        lines.append(f"// {file.name}: {len(file.data)} bytes")
        lines.append(f"alignas(zilloscope::kAssetAlignment) inline constexpr uint8_t kPack{number}[] = {{")
        for start in range(0, len(file.data), 32):
            lines.append(",".join(map(str, file.data[start:start + 32])) + ",")
        lines += ["};", "#endif"]
        calls.append(expected)
        calls += ["#ifndef ZILLOSCOPE_ASSETS_APART",
                  f'  registry.assets().give("{file.name}", kPack{number}, sizeof(kPack{number}));', "#endif"]
    lines += ["inline void register_assets(zilloscope::Registry &registry) {", *calls, "}", f"}}  // namespace {namespace}"]
    return "\n".join(lines) + "\n"


def main():
    import base64
    import json
    import sys

    if len(sys.argv) != 3:
        sys.exit("usage: assets.py <name> <file.zsp> < sections.json ({section: base64})")
    name, path = sys.argv[1], Path(sys.argv[2])
    data = write(name, {section: base64.b64decode(text) for section, text in json.load(sys.stdin).items()})
    path.write_bytes(data)
    print(f"{path.name}: {len(data)} bytes, digest {read(data).digest}")


if __name__ == "__main__":
    main()
