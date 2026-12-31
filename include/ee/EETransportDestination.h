#ifndef EE_EETRANSPORTDESTINATION_H
#define EE_EETRANSPORTDESTINATION_H

struct EETransportDestination {
    long mX, mY;
};

// Multiplayer shares one random stream. Match the Windows game even on compilers
// that evaluate EEUGLocation's arguments from left to right.
template<class Physics, class Bounds>
inline EETransportDestination EEDrawTransportFallbackTile(Physics& inPhysics, const Bounds& inBounds)
{
    const long theY = inPhysics.GetRandom(inBounds.mTop, inBounds.mBottom);
    const long theX = inPhysics.GetRandom(inBounds.mLeft, inBounds.mRight);
    return {theX, theY};
}

#endif
