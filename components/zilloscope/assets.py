"""The packs of assets (assets.h, which describes their bytes): the heavy data of a type, its pictures, its sceneries,
its tables, in one block the C++ reads in place. Written here, by the script that draws a type's assets, and read back
here to be checked before it is compiled in. Neither ESPHome nor anything else than Python's standard library: a
drawing script loads this file alone.

    data = assets.write("fighters", {"colors": bytes, "cells": bytes})
    pack = assets.read(data)        # AssetError if it is not a whole pack
    pack.name, pack.digest, pack.sections["colors"]
"""
import re
import struct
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
