#!/usr/bin/env python3
"""One call per step of matching a function: tools/func.py STEP ARGUMENTS..., from any directory.

The steps are in tools/decomp-tools/annotated/func.py; --help lists them. How to work with them: docs/matching.md.
"""
import progress  # noqa: F401  (puts the shared tools on the path)
from annotated import func

if __name__ == "__main__":
    func.run(progress.EXE.relative_to(progress.ROOT).as_posix())
