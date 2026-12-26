"""What several test files put into a project folder of their own."""
import json

from tools.lib import TOOLCHAIN


def write_toolchain(root, compiler=None, runtime=None, **parts):
    """Pin a toolchain in `root`: the msvc8 part, the runtime update and other parts by name."""
    pins = {"msvc8": {"version": "fixture", **(compiler or {})}, **parts}
    if runtime:
        pins["msvc8-runtime"] = runtime
    path = root / TOOLCHAIN
    path.parent.mkdir(parents=True)
    path.write_text(json.dumps(pins))
