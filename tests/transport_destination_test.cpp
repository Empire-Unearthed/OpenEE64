// Offline test. The Python driver supplies the production routines and RNG.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>
#include "random.inc"
#if __has_include("ee/EETransportDestination.h")
#include "ee/EETransportDestination.h"
#endif

using Pair = std::pair<long, long>;
struct RTSPhysics {
    URandom mRandom;
    long GetRandom(long, long);
};
#include "physics.inc"

struct Draws : RTSPhysics {
    std::vector<Pair> ranges;
    long GetRandom(long low, long high) {
        ranges.emplace_back(low, high);
        return RTSPhysics::GetRandom(low, high);
    }
};
static Draws* gPhysics;
struct Tile {
    long mX, y;
    long GetY() const { return y; }
};
struct EECPILocation { Tile mTile; };
struct EEAIAStarBounds {
    long mLeft, mRight, mTop, mBottom;
    void Set(Tile t) { mLeft = mRight = t.mX; mTop = mBottom = t.y; }
    void Grow(long n, bool clamp) {
        assert(n == 7 && clamp);
        mLeft = std::max(0L, mLeft - n);
        mTop = std::max(0L, mTop - n);
        mRight += n;
        mBottom += n;
    }
};
struct EEComplexUnit {
    int cargo;
    bool permitted;
    int GetNumCargoUnits() const { return cargo; }
};
struct Member { EEComplexUnit* mUnit; };
struct Land {
    std::vector<Pair> avoided;
    void AvoidTile(Tile t) { avoided.emplace_back(t.mX, t.y); }
};
struct EEUnitGoal {
    static inline int live = 0;
    Pair tile;
    bool unload;
    EEUnitGoal(long x, long y, bool unloading) : tile(x, y), unload(unloading) { ++live; }
    virtual ~EEUnitGoal() { --live; }
};
struct EEUGUnloadTransport : EEUnitGoal {
    EEComplexUnit* unit;
    EEUGUnloadTransport(EEComplexUnit* u, long x, long y, bool flag)
        : EEUnitGoal(x, y, true), unit(u) { assert(flag); }
    bool CanUnloadAtDestination() const { assert(unit->cargo); return unit->permitted; }
};
struct EEUGLocation : EEUnitGoal {
    EEUGLocation(float x, float y, float z, bool a, bool forced, bool face, float yaw, bool b, bool c)
        : EEUnitGoal(x, y, false) { assert(!z && a && forced && !face && !yaw && !b && !c); }
};
struct Order { EEComplexUnit* unit; Pair tile; bool unload; };
struct Group {
    std::vector<Member*> mUnits;
    Land* mLand = nullptr;
    int mCargoStage = 0;
    enum { kActionPrepareToMove = 1 };
    bool accept = true;
    std::vector<Order> orders;
    bool GiveGoal(EEComplexUnit* u, EEUnitGoal* goal, long arg, int action) {
        assert(arg == 0 && action == kActionPrepareToMove);
        orders.push_back({u, goal->tile, goal->unload});
        if (accept)
            delete goal;
        return accept;
    }
};
#include "groups.inc"

template<class T>
bool destination(const char* kind, Tile center, unsigned seed, Pair expected, unsigned after)
{
    Draws draws;
    gPhysics = &draws;
    draws.mRandom.SetSeed(seed);
    EEComplexUnit empty{0, false};
    Member member{&empty};
    T group;
    group.mUnits = {&member};
    group.UnloadAt({center});
    assert(group.orders.size() == 1 && !group.orders[0].unload);
    Pair got = group.orders[0].tile;
    std::printf("%s seed %u -> (%ld, %ld), next state %lu\n",
                kind, seed, got.first, got.second, draws.mRandom.GetSeed());
    assert(draws.mRandom.GetSeed() == after && EEUnitGoal::live == 0);
    return got == expected && draws.ranges == std::vector<Pair>{
        {center.y - 7, center.y + 7}, {center.mX - 7, center.mX + 7}};
}

template<class T>
void orders(bool accept)
{
    Draws draws;
    draws.mRandom.SetSeed(17);
    gPhysics = &draws;
    Land land;
    EEComplexUnit empty{0, false}, permitted{1, true}, blocked{2, false};
    Member a{&empty}, b{&permitted}, c{&blocked};
    T group;
    group.mLand = &land;
    group.accept = accept;
    group.UnloadAt({{2, 5}});
    assert(group.mCargoStage == 2 && group.orders.empty() && draws.ranges.empty());

    group.mUnits = {&b};
    group.UnloadAt({{2, 5}});
    assert(group.orders.size() == 1 && group.orders[0].unload);
    assert(draws.ranges.empty() && EEUnitGoal::live == 0 && land.avoided.empty());

    // Both loops run in reverse. B unloads immediately, then A and C take
    // successive pairs from the same stream, even if GiveGoal rejects them.
    group.orders.clear();
    group.mUnits = {&a, &b, &c};
    group.UnloadAt({{2, 5}});
    assert(group.mCargoStage == 2 && EEUnitGoal::live == 0);
    assert((land.avoided == std::vector<Pair>{{2, 5}}));
    assert((draws.ranges == std::vector<Pair>{{0, 12}, {0, 9}, {0, 12}, {0, 9}}));
    assert(group.orders.size() == 3);
    const auto& order = group.orders;
    assert(order[0].unit == &permitted && order[0].unload && order[0].tile == Pair(2, 5));
    URandomIntegers reference;
    reference.SetSeed(17);
    for (int i = 1; i <= 2; ++i) {
        const long y = reference.Generate(0, 12);
        const long x = reference.Generate(0, 9);
        assert(order[i].unit == (i == 1 ? &empty : &blocked));
        assert(!order[i].unload && order[i].tile == Pair(x, y));
    }
    assert(reference.GetSeed() == draws.mRandom.GetSeed());
}

template<class T>
bool check(const char* kind)
{
    bool first = destination<T>(kind, {32, 96}, 12345, {34, 92}, 1255958651);
    bool second = destination<T>(kind, {192, 128}, 46802, {185, 131}, 19614684);
    if (first && second) {
        orders<T>(true);
        orders<T>(false);
    }
    return first && second;
}

int main()
{
    bool sea = check<Sea>("sea");
    bool air = check<Air>("air");
    bool space = check<Space>("space");
    return sea && air && space ? 0 : 1;
}
