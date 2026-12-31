// The manager's actual methods run against an in-memory ring and a fake server.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <map>

constexpr int kErrorOK = 0;
constexpr unsigned char kSlotNone = 0xff;
constexpr unsigned char kSlotServer = 0xfe;

struct Lock {
    static inline Lock* held = nullptr;
    unsigned entries = 0;
    void Enter() { assert(!held); held = this; ++entries; }
    void Leave() { assert(held == this); held = nullptr; }
};
Lock sent, transfers;
bool missedLock = false;

void checkSentLock()
{
    // Report lock failures after the scans so a bad iterator is diagnosed first.
    if (Lock::held != &sent)
        missedLock = true;
}

struct Responses {
    using Map = std::map<unsigned char, bool>;
    using value_type = Map::value_type;
    Map slots;

    struct iterator {
        Map::iterator pos, limit;
        bool operator==(const iterator& other) const { return pos == other.pos; }
        bool operator!=(const iterator& other) const { return pos != other.pos; }
        void check(const char* operation) const {
            checkSentLock();
            if (pos == limit) {
                std::fprintf(stderr, "Invalid %s at response map end\n", operation);
                std::abort();
            }
        }
        const value_type* operator->() const { check("dereference"); return &*pos; }
        void operator++() { check("increment"); ++pos; }
    };

    iterator begin() { checkSentLock(); return {slots.begin(), slots.end()}; }
    iterator end() { checkSentLock(); return {slots.end(), slots.end()}; }
    iterator find(unsigned char slot) { checkSentLock(); return {slots.find(slot), slots.end()}; }
    iterator upper_bound(unsigned char slot) { checkSentLock(); return {slots.upper_bound(slot), slots.end()}; }
    void insert(value_type entry) { checkSentLock(); slots.insert(entry); }
    void erase(iterator it) { it.check("erase"); slots.erase(it.pos); }
};

struct NEMMSentMessage {
    Responses mResponded;
    unsigned char mOutstanding = 0;
};

struct NEMMClient {
    unsigned long mResponseTimes[10], mAverageResponseTime, *mResponseTime, mLowestCT;
    unsigned short mCPU, mCPUHistory[240], *mCPUHistoryCursor;
    ~NEMMClient() { checkSentLock(); }
};
struct TransferQueue {
    static inline unsigned created = 0;
    TransferQueue() { assert(Lock::held == &transfers); ++created; }
};
struct Server {
    unsigned resets = 0;
    unsigned char last = kSlotNone;
    void ResetClientConnection(unsigned char slot) {
        assert(!Lock::held);
        ++resets;
        last = slot;
    }
};

struct NEMessageManager {
    Lock *mSentMessagesLock = &sent, *mXfersLock = &transfers;
    Server server, *mServer = &server;
    NEMMSentMessage mSentMessages[50], *mCurrentSentMessage = mSentMessages + 1;
    unsigned long mCurrentMessageNumber = 51;
    std::map<unsigned char, NEMMClient*> mClients;
    std::map<unsigned char, TransferQueue*> mXfers;
    unsigned char mNumClients = 0;

    NEMMSentMessage* GetSentMessage(unsigned long number);
    unsigned char WhoHasNotResponded(unsigned long number);
    unsigned char WhoHasNotRespondedNext(unsigned char previous, unsigned long number);
    long RegisterSlot(unsigned char slot);
    void UnregisterSlot(unsigned char slot);
    ~NEMessageManager() {
        assert(mClients.empty());
        for (auto& entry : mXfers)
            delete entry.second;
    }
};

#include "response_slots.inc"

int main()
{
    NEMessageManager m;
    auto& latest = m.mSentMessages[1];
    auto& slots = latest.mResponded.slots;
    assert(m.WhoHasNotResponded(50) == kSlotNone);
    assert(m.WhoHasNotRespondedNext(kSlotNone, 50) == kSlotNone);
    assert(m.WhoHasNotResponded(0) == kSlotNone); // expired
    assert(m.WhoHasNotRespondedNext(3, 51) == kSlotNone); // not sent
    assert(!Lock::held && !missedLock && sent.entries == 4);

    for (unsigned char slot : {1, 3, 6, 7})
        assert(m.RegisterSlot(slot) == kErrorOK);
    assert(m.RegisterSlot(3) == 1);
    assert(!Lock::held && transfers.entries == 4 && m.mNumClients == 4);
    for (auto& entry : m.mSentMessages)
        assert(entry.mResponded.slots.size() == 4);
    slots[1] = slots[6] = true;
    latest.mOutstanding = 2;
    assert(m.WhoHasNotResponded(50) == 3);
    assert(m.WhoHasNotRespondedNext(2, 50) == 3); // absent predecessor
    assert(m.WhoHasNotRespondedNext(3, 50) == 7);
    assert(m.WhoHasNotRespondedNext(7, 50) == kSlotNone);
    assert(m.WhoHasNotRespondedNext(kSlotServer, 50) == kSlotNone);
    assert(m.WhoHasNotRespondedNext(kSlotNone, 50) == kSlotNone);

    auto* queue = m.mXfers.at(3);
    m.UnregisterSlot(3);
    assert(m.server.resets == 1 && m.server.last == 3 && m.mNumClients == 3);
    assert(m.WhoHasNotRespondedNext(3, 50) == 7);
    assert(latest.mOutstanding == 1 && !m.mClients.count(3));
    for (auto& entry : m.mSentMessages)
        assert(!entry.mResponded.slots.count(3));
    m.UnregisterSlot(3);
    assert(!Lock::held && m.server.resets == 1 && m.mNumClients == 3);

    for (int i = 0; i < 3; ++i) {
        assert(m.RegisterSlot(3) == kErrorOK);
        assert(m.mXfers.at(3) == queue && TransferQueue::created == 4);
        assert(m.WhoHasNotResponded(50) == 3);
        m.UnregisterSlot(3);
    }
    slots[7] = true;
    latest.mOutstanding = 0;
    assert(m.WhoHasNotResponded(50) == kSlotNone);
    assert(m.WhoHasNotRespondedNext(1, 50) == kSlotNone);
    assert(m.WhoHasNotResponded(1) == 1); // oldest retained message
    for (unsigned char slot : {1, 6, 7})
        m.UnregisterSlot(slot);
    assert(!m.mNumClients && !Lock::held && !missedLock);
    std::puts("Response slot scans, disconnects and lock boundaries passed");
}
