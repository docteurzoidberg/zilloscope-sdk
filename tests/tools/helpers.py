"""What the tool tests share."""
import atexit
import hashlib
import shutil
import tempfile


def temporary_folder() -> str:
    """tempfile.mkdtemp(), removed when the tests end (left in the system's temporary folder otherwise)."""
    folder = tempfile.mkdtemp(prefix="zs-test-")
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    return folder


class FakeHome:
    """A copy method over a dict {path on Home Assistant: bytes}."""

    automatic = True

    def __init__(self, held=None):
        self.held = dict(held or {})
        self.put_calls, self.removed = [], []

    def where(self, folder):
        return folder.absolute

    def hashes(self, folder, names):
        return {n: hashlib.sha256(self.held[f"{folder.path}/{n}"]).hexdigest() if f"{folder.path}/{n}" in self.held else None
                for n in names}

    def listing(self, folder):
        prefix = folder.path + "/"
        return [(k[len(prefix):], len(v)) for k, v in self.held.items() if k.startswith(prefix)]

    def put(self, folder, source, names):
        self.put_calls.append(list(names))
        for name in names:
            self.held[f"{folder.path}/{name}"] = (source / name).read_bytes()

    def remove(self, folder, names):
        self.removed.extend(names)
        for name in names:
            del self.held[f"{folder.path}/{name}"]
