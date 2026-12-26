"""What several test files put into a project folder of their own."""
import json

from tools.lib import TOOLCHAIN  # puts tools/decomp-tools on the path
from compare.samples import (BASE, coff_bytes, image, object_code_labels, object_common, object_data,  # noqa: F401
                             pe_bytes, pe_import_bytes)


def write_toolchain(root, compiler=None, runtime=None, **parts):
    """Pin a toolchain in `root`: the msvc8 part, the runtime update and other parts by name."""
    pins = {"msvc8": {"version": "fixture", **(compiler or {})}, **parts}
    if runtime:
        pins["msvc8-runtime"] = runtime
    path = root / TOOLCHAIN
    path.parent.mkdir(parents=True)
    path.write_text(json.dumps(pins))
