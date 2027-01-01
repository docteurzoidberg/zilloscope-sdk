"""Unit tests of the packs of assets (components/zilloscope/assets.py): what it writes and reads, on the vectors the
C++ reads too (tests/assets/vectors.txt, tests/contracts_test.cpp)."""
import base64
import importlib.util
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "components" / "zilloscope"))

import assets  # noqa: E402

VECTORS = ROOT / "tests" / "assets" / "vectors.txt"


def unhex(word):
    return b"" if word == "-" else bytes.fromhex(word)


class Vectors(unittest.TestCase):
    def test_the_file_is_the_one_its_script_writes(self):
        spec = importlib.util.spec_from_file_location("make_asset_vectors", VECTORS.with_name("make_vectors.py"))
        script = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(script)
        self.assertEqual(script.vectors(), VECTORS.read_text(encoding="utf-8"))

    def test_each_read_as_the_cpp_reads_it(self):
        seen = {"pack": 0, "refused": 0}
        for line in VECTORS.read_text(encoding="utf-8").splitlines():
            if not line or line.startswith("#"):
                continue
            kind, data, *expected = line.split()
            seen[kind] += 1
            with self.subTest(line=line[:100]):
                if kind == "refused":
                    with self.assertRaises(assets.AssetError) as refusal:
                        assets.read(unhex(data))
                    self.assertEqual(refusal.exception.result, expected[0])
                    continue
                pack = assets.read(unhex(data))
                self.assertEqual([pack.name, pack.digest], expected[:2])
                sections = {word.split("@")[0]: unhex(word.split("=")[1]) for word in expected[2:]}
                self.assertEqual(pack.sections, sections)
        self.assertGreater(min(seen.values()), 3)


class Writing(unittest.TestCase):
    def test_the_order_given_changes_nothing(self):
        self.assertEqual(assets.write("p", {"a": b"1", "b": b"22"}), assets.write("p", {"b": b"22", "a": b"1"}))

    def test_its_digest_tells_its_name_its_sections_and_their_bytes(self):
        packs = [assets.write("p", {"a": b"1"}), assets.write("q", {"a": b"1"}), assets.write("p", {"b": b"1"}),
                 assets.write("p", {"a": b"2"}), assets.write("p", {"a": b"1\0"})]
        self.assertEqual(len({assets.read(pack).digest for pack in packs}), len(packs))

    def test_refused_names_and_numbers_of_sections(self):
        for name in ("", "A", "a-b", "a b", "é", "n" * 24, "a\n"):
            with self.subTest(name=name):
                with self.assertRaises(ValueError):
                    assets.write(name, {"a": b""})
                with self.assertRaises(ValueError):
                    assets.write("p", {name: b""})
        with self.assertRaises(ValueError):
            assets.write("p", {})
        with self.assertRaises(ValueError):
            assets.write("p", {f"s{i}": b"" for i in range(257)})
        self.assertEqual(len(assets.read(assets.write("p", {f"s{i}": b"" for i in range(256)})).sections), 256)

    def test_written_for_a_script_in_another_language(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "p.zsp"
            sections = {"a": b"\x00\xff", "b": b""}
            subprocess.run([sys.executable, assets.__file__, "p", path], check=True, capture_output=True, text=True,
                           input=json.dumps({name: base64.b64encode(data).decode() for name, data in sections.items()}))
            self.assertEqual(path.read_bytes(), assets.write("p", sections))


if __name__ == "__main__":
    unittest.main()
