"""Compile the game's actual restore expressions on the host and check Windows-width results."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from multiplayer_regression import simulation_compiler

# Synthetic millisecond offsets from a clock one hour into a game, in FIELDS order.
CLOCK = 3_600_000
DELAYS = [
    [1000, 900000, 300000, -500, 5000, 3600000, 1 - CLOCK, 750, 250, 1250, 600000, 30000],
    [-50, 300000, 60000, -75000, -900, 900000, -1800000, -60, 750, -500, 120000, 180000],
    [250, 3600000, 45000, 100, 7500, 1800000, -360000, 100, 1250, -750, 300000, 600000],
    [500, 1800000, 1000, 1500, -4500, 600000, -36000, 25, 500, 50, 30000, 120000],
    [750, 600000, 120000, -1500, 600, 300000, -3600, 500, 1500, 250, 900000, 150000],
]
FIELDS = [
    ("EECPBuildManager", "mNextUpdateTime"),
    ("EECPCivilizationManager", "mNextEpochAdvanceTime"),
    ("EECPCivilizationManager", "mNextGarrisonTime"),
    ("EECPCivilizationManager", "mNextMoraleBuildingTime"),
    ("EECPWallManager", "mNextTime"),
    ("EECPCivilizationManager", "mNextFortressTime"),
    ("EECPResourceManager", "mTime170"),
    ("EECPResourceManager", "mNextWantedGatherersTime"),
    ("EECPResourceManager", "mNextAssignGatherersTime"),
    ("EECPResourceManager", "mNextResourceCheckTime"),
    ("EEComputerPlayer", "mNextAttackTime"),
    ("EEComputerPlayer", "mNextExpansionTime"),
]


def run():
    code = ['#include <stdint.h>', '#include <cstdio>',
            'struct Physics { long mGameTime; };',
            'struct Timers { bool mAdvancingEpoch, mScheduleEpochAdvance;']
    cases = []
    for idx, (name, field) in enumerate(FIELDS):
        code.append(f'unsigned long {field};')
        paths = ['src', 'src/Art of Conquest'] if name == 'EEComputerPlayer' else ['src']
        for game, prefix in enumerate(paths):
            path = ROOT / prefix / 'Empire Earth/AI Thread' / (name + '.cpp')
            source = path.read_text(encoding='latin1')
            routine = 'RepairPointers' if name == 'EEComputerPlayer' else 'Restore'
            start = source.index('long ' + name + '::' + routine + '(')
            body = source[start:source.index('\n}', start)]
            pattern = rf'this->{field}\s*(?:\+=|=)[^;]+;'
            statement, = re.findall(pattern, body)
            epoch = field == 'mNextEpochAdvanceTime'
            if epoch:
                statement = body[body.index('if (this->mNextEpochAdvanceTime >'):body.index(statement)] + statement
            method = f'check{idx}_{game}'
            code.append(f'''bool {method}(long now, uint32_t delay, uint32_t expected) {{
                Physics clock{{now}}; Physics* gPhysics = &clock;
                unsigned long theTime = gPhysics->mGameTime;
                this->{field} = delay;
                mAdvancingEpoch = true; mScheduleEpochAdvance = false;
                {statement}
                if ({int(epoch)} && delay > 4000000000u)
                    return !mAdvancingEpoch && mScheduleEpochAdvance && this->{field} == delay;
                return mAdvancingEpoch && !mScheduleEpochAdvance
                    && this->{field} == expected;
            }}''')
            pairs = [(CLOCK, r[idx]) for r in DELAYS]
            pairs += [(CLOCK, max(r[idx], 0)) for r in DELAYS]
            pairs += [(0, 0), (170, -170), (170, -1), (200, 0), (0xfffffffe, 4),
                      (450000000, 4000000000), (450000000, 4000000001)]
            for now, delay in pairs:
                # Encode the offset as it appears on disk. Compute the expected deadline independently.
                expected = (now + delay) & 0xffffffff
                cases.append(f'failures += !t.{method}(static_cast<long>({now}ul), {delay & 0xffffffff}u, {expected}u);')
    assert len(cases) == 238
    code += ['};', 'int main() { Timers t{}; int failures = 0;', *cases,
             f'std::printf("%d failures in {len(cases)} timer checks\\n", failures);',
             'return failures != 0; }']
    with tempfile.TemporaryDirectory() as temp:
        src = Path(temp) / 'restore.cpp'
        src.write_text('\n'.join(code))
        binary = Path(temp) / 'test'
        subprocess.run([*simulation_compiler(), src, '-o', binary], check=True)
        subprocess.run([binary], check=True)


if __name__ == '__main__':
    run()
