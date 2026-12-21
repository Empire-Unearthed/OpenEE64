"""Run RTSMiniMap::Ping with controlled map-to-cell projections, without game assets."""
from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]
source = (root / 'src/RTS Engine/Map/RTSMiniMap.cpp').read_text()
start = source.index('void RTSMiniMap::Ping(')
ping = source[start:source.index('\n}', start) + 2]

# Use the production function body. Stub only its inputs and the minimap storage.
fixture = r"""
#include <cassert>
#include <cmath>
#include <cstdio>
#include <list>

struct GE2DPoint {
    float x, y;
    GE2DPoint(float a = 0, float b = 0) : x(a), y(b) {}
    float GetX() const { return x; }
    float GetY() const { return y; }
};

struct Projection {
    GE2DPoint projected;
    unsigned calls = 0;
    void Apply(GE2DPoint, GE2DPoint& result) {
        ++calls;
        result = projected;
    }
};

struct RTSMiniMapCell { unsigned char mX, mY; };

struct RTSMiniMap {
    Projection mMapToCell;
    long mBattleFlagsWidth = 64, mBattleFlagsHeight = 64;
    unsigned char mBattleFlags[4096] = {};
    std::list<RTSMiniMapCell> mBattleCells;
    void Ping(const GE2DPoint&);
};
"""

checks = r"""
int main()
{
    RTSMiniMap map;
    auto& projection = map.mMapToCell;
    // An off-map input is invalid even if it happens to project to a valid cell.
    projection.projected = {10, 10};
    map.Ping({-10000, -10000});
    map.Ping({-1, 1});
    map.Ping({1, -1});
    map.Ping({NAN, 0});
    map.Ping({0, NAN});
    if (projection.calls || !map.mBattleCells.empty()) {
        std::fprintf(stderr, "Invalid map coordinates reached the projection\n");
        return 1;
    }

    for (float f : {-3968.f, -1.f, 64.f, 65536.f, INFINITY, -INFINITY, NAN}) {
        projection.projected = {f, 31};
        map.Ping({0, 0});
        projection.projected = {31, f};
        map.Ping({0, 0});
    }
    assert(map.mBattleCells.empty());
    for (auto flag : map.mBattleFlags)
        assert(flag == 0);

    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            projection.projected = {x + 0.999f, y + 0.999f};
            map.Ping({1, 1});
            assert(map.mBattleCells.size() == static_cast<size_t>(64 * y + x + 1));
            assert(map.mBattleCells.back().mX == x && map.mBattleCells.back().mY == y);
            assert(map.mBattleFlags[64 * y + x] == 8);
            map.mBattleFlags[64 * y + x] = 1;
            map.Ping({1, 1});
            assert(map.mBattleFlags[64 * y + x] == 8);
        }
    }
    assert(map.mBattleCells.size() == 4096);

    // Rounding near the origin can put a valid projection just below zero.
    RTSMiniMap corner;
    corner.mMapToCell.projected = {-0.000003f, -0.000002f};
    corner.Ping({0, 0});
    assert(corner.mBattleCells.size() == 1 && corner.mBattleFlags[0] == 8);
    std::puts("PASS 4096 cells, refresh, corner rounding and 19 invalid inputs or projections");
}
"""

with tempfile.TemporaryDirectory() as directory:
    cpp = Path(directory) / 'ping.cpp'
    cpp.write_text(fixture + ping + checks)
    exe = cpp.with_suffix('')
    subprocess.run(['clang++', '-std=c++17', '-O1', '-fsanitize=address,undefined,float-cast-overflow',
                    '-fno-sanitize-recover=all', cpp, '-o', exe], check=True)
    sys.exit(subprocess.run([exe], timeout=10).returncode)
