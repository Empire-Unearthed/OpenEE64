"""Run from any directory with python3 tests/transport_destination_test.py."""
import re
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from multiplayer_regression import simulation_compiler


def definition(path, signature):
    """The engine keeps top-level closing braces in column one."""
    text = (ROOT / path).read_text()
    start = text.index(signature + "\n{")
    return text[start:text.index("\n}", start) + 2] + "\n"


def run():
    # Exercise the actual three routines with only their surroundings replaced.
    methods = []
    problems = []
    for kind in ("Sea", "Air", "Space"):
        prefix = "src/Art of Conquest" if kind == "Space" else "src"
        name = f"EECPASG{kind}Transport"
        path = f"{prefix}/Empire Earth/AI Thread/{name}.cpp"
        body = definition(path, f"void {name}::UnloadAt(const EECPILocation& inLocation)")
        methods.append(f"struct {kind} : Group {{\n" + body.replace(name + "::", "") + "};\n")
        code = "".join(body.split())
        loops = re.findall(r"for\((\w+)=((?:this->)?\w+)\.size\(\)-1;\1>=0;\1--\)", code)
        pair = re.search(r"\b(\w+)\s*=\s*EEDrawTransportFallbackTile\s*\(\s*\*gPhysics,\s*theBounds\s*\);", body)
        if ("GetRandom(" in code or code.count("EEDrawTransportFallbackTile(") != 1
                or [name for _, name in loops] != ["this->mUnits", "theFailed"] or not pair
                or f"newEEUGLocation((float){pair[1]}.mX,(float){pair[1]}.mY," not in code):
            problems.append(kind)
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder / "random.inc").write_text(
            definition("include/lle/LowLevelEngineCore.h", "inline long UMFloatToLong(float inValue)")
            + '#define LLE_API\n#include "lle/URandom.h"\n#undef LLE_API\n'
            + definition("src/Low-Level Engine/Graphics Engine/GEBitmap.cpp", "double URandom::Generate()"))
        (folder / "physics.inc").write_text(
            definition("src/RTS Engine/Physics/RTSPhysics.cpp",
                       "long RTSPhysics::GetRandom(long inMinimum, long inMaximum)"))
        (folder / "groups.inc").write_text("".join(methods))
        binary = folder / "transport-test"
        subprocess.run([*simulation_compiler(),
                        "-I", ROOT / "include", "-I", folder,
                        ROOT / "tests/transport_destination_test.cpp", "-o", binary], check=True)
        result = subprocess.run([binary])
        if problems:
            raise SystemExit("Check the fallback call and reverse loops in " + ", ".join(problems))
        result.check_returncode()


if __name__ == "__main__":
    run()
