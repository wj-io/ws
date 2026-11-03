"""Import bridge for test scripts run directly from tests/."""
import importlib.util
from pathlib import Path

_path = Path(__file__).resolve().parents[1] / "tools/build_paths.py"
_spec = importlib.util.spec_from_file_location("_ws_test_build_paths", _path)
_module = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_module)
host_platform = _module.host_platform
default_build_dir = _module.default_build_dir
default_binary = _module.default_binary
ensure_build_platform = _module.ensure_build_platform
