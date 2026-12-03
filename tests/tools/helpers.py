"""What the tool tests share."""
import atexit
import shutil
import tempfile


def temporary_folder() -> str:
    """tempfile.mkdtemp(), removed when the tests end (left in the system's temporary folder otherwise)."""
    folder = tempfile.mkdtemp(prefix="zs-test-")
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    return folder
