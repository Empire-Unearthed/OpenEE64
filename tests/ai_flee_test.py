"""Exercise the successful and failed escape search in the actual AI flee routine."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from multiplayer_regression import simulation_compiler


def definition(path, signature):
    text = (ROOT / path).read_text(encoding="latin1")
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2] + "\n"


def prepare(folder):
    flee = definition("src/Empire Earth/AI Thread/EECPAttackSubGroupUnit.cpp",
                      "void EECPAttackSubGroupUnit::Flee()")
    start = flee.index("if (EEFOFindLocation(")
    end = flee.index("\n                }", start) + len("\n                }")
    (folder / "escape.inc").write_text(flee[start:end])
    (folder / "random.inc").write_text(
        definition("include/lle/LowLevelEngineCore.h", "inline long UMFloatToLong(float inValue)")
        + '#define LLE_API\n#include "lle/URandom.h"\n#undef LLE_API\n'
        + definition("src/Low-Level Engine/Graphics Engine/GEBitmap.cpp", "double URandom::Generate()")
        + "struct RTSPhysics { URandom mRandom; double GetRandom(float, float); };\n"
        + definition("src/RTS Engine/Physics/RTSPhysics.cpp", "double RTSPhysics::GetRandom(float"))
    source = folder / "ai_flee.cpp"
    source.write_bytes((ROOT / "tests/ai_flee_test.cpp").read_bytes())
    return source


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp) / "ai-flee"
        subprocess.run([*simulation_compiler(),
                        "-I", ROOT / "include", prepare(Path(tmp)), "-o", binary], check=True)
        raise SystemExit(subprocess.run([binary]).returncode)
