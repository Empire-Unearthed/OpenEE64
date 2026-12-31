#ifndef GX_BIND_GUARD_H
#define GX_BIND_GUARD_H

// A ring rollover can submit many times between pictures. Reopen the gate
// only on a new presentation attempt, even if the last picture was skipped.
struct GXBindGuard {
    unsigned long long frame = 0, retry = 0;
    unsigned delay = 0;

    void NextFrame() { ++frame; }
    bool CanTry() const { return frame >= retry; }
    bool Failed()
    {
        bool first = !delay;
        delay = first ? 1 : delay < 32 ? delay * 2 : 32;
        retry = frame + delay;
        return first;
    }
    void Succeeded() { delay = 0; retry = 0; }
};

#endif
