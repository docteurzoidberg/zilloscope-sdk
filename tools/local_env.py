"""Settings of the local installation, now in zstool.env (environment, then .env, then .env.example); kept for the
tools that import it.

Usage from a tool: sys.path holds tools/, then `from local_env import local_env` and `local_env()["ZS_HA_HOST"]`."""
from zstool.env import settings as local_env  # noqa: F401
