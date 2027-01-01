"""What the Debug build has besides its own sources: `make Debug` links it with what prepare() returns (BUILDS in tools/settings.py).

log.c holds an identity of the build, and saga_debug_capture.exe stands beside the program. It is a process of its own that
copies the program's output into the log.
"""
import match
from annotated import link, matching
from tools.debug_identity import build_identity

DEBUG = match.SRC / "debug"


def compiled(source, *flags):
    obj = match.BUILD / f"debug__{source}.obj"
    done = matching.cl(DEBUG / source, *flags, f"/FoZ:{obj}")
    if done.returncode:
        matching.die(f"{source} does not compile:\n{done.stdout}")
    return obj


def prepare(objects):
    helper = match.ROOT / "build/saga_debug_capture.exe"
    said, made = link.run([compiled("log_copier.c")], helper, flags=["/DEBUG"], subsystem="console")
    if not made:
        matching.die(f"{helper.name} does not link:\n{said}")
    at = next(index for index, (name, _) in enumerate(objects) if name == "debug/stream_capture.c") + 1
    log = compiled("log.c", f'/DSAGA_BUILD_ID="{build_identity(match.ROOT)}"')
    return [*objects[:at], ("debug/log.c", log), *objects[at:]]
