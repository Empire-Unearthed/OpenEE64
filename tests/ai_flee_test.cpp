// ai_flee_test.py supplies the game's generator and the escape branch of Flee().
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "random.inc"

struct Tile {
    long x, y;
    long GetX() const { return x; }
    long GetY() const { return y; }
};

struct EEUGLocation {
    static inline int live = 0;
    float x, y;
    EEUGLocation(float x, float y, float z, bool a, bool forced, bool face, float yaw, bool waypoint, unsigned char state)
        : x(x), y(y) {
        assert(!z && a && forced && !face && !yaw && !waypoint && !state);
        ++live;
    }
    ~EEUGLocation() { --live; }
};

struct Escape {
    enum { kActionPrepareToMove = 1 };
    int mUnit = 1, attempts = 0, searches = 0;
    bool found, accept;
    EEUGLocation* transferred = nullptr;
    float x = 0, y = 0;

    bool EEFOFindLocation(int, Tile&, URandom&, int, int limit) {
        assert(limit == 15);
        ++searches;
        return found; // The seed represents the state just after searching.
    }
    bool GiveGoal(int unit, EEUGLocation* goal, int queue, int action) {
        assert(unit == mUnit && queue == 0 && action == kActionPrepareToMove);
        ++attempts;
        x = goal->x;
        y = goal->y;
        if (accept)
            transferred = goal;
        return accept;
    }
    void flee(Tile theTile, RTSPhysics* gPhysics) {
        int theBounds = 0, theScreen = 0;
#include "escape.inc"
    }
    Escape* mSubGroup = this;
};

bool check(unsigned seed, Tile tile, bool found, bool accept) {
    RTSPhysics actual, reference;
    actual.mRandom.SetSeed(seed);
    reference.mRandom.SetSeed(seed);
    Escape escape;
    escape.found = found;
    escape.accept = accept;
    escape.flee(tile, &actual);
    assert(escape.searches == 1 && escape.attempts == int(found));
    assert((escape.transferred != nullptr) == (found && accept));
    assert(EEUGLocation::live == int(found && accept));
    delete escape.transferred;
    assert(EEUGLocation::live == 0);
    if (!found)
        return actual.mRandom.GetSeed() == seed;

    // Windows x64 evaluated Y first. Check both axes even when their checksum sum agrees.
    const float y = reference.GetRandom(0.05f, 0.95f) + tile.y;
    const float x = reference.GetRandom(0.05f, 0.95f) + tile.x;
    if (escape.x != x || escape.y != y)
        std::printf("seed %u tile (%ld,%ld) -> (%.9f,%.9f) state %lu expected (%.9f,%.9f)\n",
                    seed, tile.x, tile.y, escape.x, escape.y, actual.mRandom.GetSeed(), x, y);
    return escape.x == x && escape.y == y && actual.mRandom.GetSeed() == reference.mRandom.GetSeed();
}

int main() {
    int failures = 0;
    const unsigned seeds[] = {1, 17, 12345, 0x7fffffffu};
    const Tile tiles[] = {{16, 96}, {255, 224}, {0, 0}};
    for (auto seed : seeds)
        for (auto tile : tiles) {
            failures += !check(seed, tile, false, false);
            failures += !check(seed, tile, true, false);
            failures += !check(seed, tile, true, true);
        }
    std::printf("%d failures in 36 AI escape checks\n", failures);
    return failures != 0;
}
