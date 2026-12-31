"""Run the offline multiplayer checks from any directory with Python 3."""
import os
from pathlib import Path
import subprocess
import sys

TESTS = Path(__file__).resolve().parent
DRIVERS = (
    "transport_destination_test.py",
    "restore_timers_test.py",
    "ai_flee_test.py",
    "save_ack_test.py",
    "response_slots_test.py",
    "gx_bind_test.py",
)


def simulation_compiler():
    """Use the game's arithmetic and C++ dialect for the extracted AI code. Keep assertions enabled."""
    sys.path.insert(0, str(TESTS.parent / "tools"))
    import clang_build
    import xbuild

    target = xbuild.Target(xbuild.host_target_name())
    return [os.environ.get("CXX", "clang++"), "-std=c++17", "-O1", "-fno-strict-aliasing", "-fwrapv",
            *clang_build.FLOAT_MODEL, "-D_GLIBCXX_BITS_SPECFUN_H=1", "-U__OPTIMIZE__",
            *xbuild.game_dialect_flags(target, True)]


def main():
    for name in DRIVERS:
        if not (TESTS / name).is_file():
            raise SystemExit(f"Missing multiplayer test: {name}")
    for name in DRIVERS:
        print(f"Running {name}", flush=True)
        result = subprocess.run([sys.executable, "-I", TESTS / name])
        if result.returncode:
            raise SystemExit(result.returncode)


if __name__ == "__main__":
    main()
