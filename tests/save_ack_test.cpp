// Only the surrounding devices and game singletons are simulated.
#ifdef NDEBUG
#error This fixture requires assertions.
#endif
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "lle/NEMessageID.h"
#include "ee/EEMessageID.h"
#define ESVERIFY_AT(e, line) assert(e)
constexpr long kErrorOK = 0;
static unsigned long now = 5000;
unsigned long TMGetTime() { return now; }
struct Lock {
    int depth = 0;
    void Enter() { ++depth; }
    void Leave() { assert(depth == 1); --depth; }
    void Set() {}
};
static int disposed;
struct NEMessage {
    unsigned char type, from = 0, to = 0;
    bool available = true, continuation = false;
    int refs = 1;
    NEMessage(unsigned char t, bool = false) : type(t) {}
    virtual ~NEMessage() { ++disposed; }
    void Dereference() { if (!--refs) delete this; }
    unsigned char GetType() const { return type; }
    void SetForSpecificSlot(unsigned char slot) { to = slot; }
    void SetOriginatingSlot(unsigned char slot) { from = slot; }
    unsigned char GetOriginatingSlot() { return from; }
    bool GetContinuesPlayerInput() { return continuation; }
    bool GetCountsTowardsPlayerInputThrottle() { return true; }
    virtual bool GetCanSendWhilePaused() const { return false; }
    virtual bool GetSendToAllAndWaitMessageID(unsigned long&) const { return false; }
    bool GetIsAvailableToSend() { return available; }
    void GetMessageLabel() {}
    virtual bool IsResponse(NEMessage*) { return false; }
    virtual void Execute() { assert(false); }
};
using EEMessage = NEMessage;
struct EEMLoadOrSaveGameResponse : EEMessage {
    int32_t mTick;
    EEMLoadOrSaveGameResponse(long);
    #include "paused.inc"
};
struct EEMLoadOrSaveGame : EEMessage {
    unsigned long wait;
    int32_t mTick;
    bool mIsAutoSave = true, mIsQuiet = true;
    const char* mFileName = "synthetic.ees";
    int mTime = 0;
    EEMLoadOrSaveGame(unsigned long id, int t) : EEMessage(kMessageLoadOrSaveGame), wait(id), mTick(t) {}
    bool GetSendToAllAndWaitMessageID(unsigned long& id) const override { id = wait; return true; }
    bool IsResponse(NEMessage*) override;
    long LoadOrSave();
    void Execute() override;
};
struct Recorder {
    void (*mCallbackFunction)(NEMessage*, void*);
    void* mCallbackData;
    void Process(NEMessage*);
};
struct NESynchronousClient {
    NESynchronousClient();
    #include "config.inc"
    unsigned long mLastUserInputTime = 5000, mUserInputsThisSecond = 0, mLastPlaybackTick = 0;
    bool playback = false;
    bool mIsMultiplayerSession = true, mIsGamePaused = false;
    unsigned char mMySendToSlot = 3;
    Lock lock, *mOutgoingMessagesLock = &lock;
    std::deque<NEMessage*> mOutgoingMessages;
    Recorder recorder{RecordPlaybackCallback, this}, *mRecordPlayback = &recorder;
    std::vector<NEMessage*> replies;
    ~NESynchronousClient() { for (auto m : replies) m->Dereference(); assert(!lock.depth && mOutgoingMessages.empty()); }
    bool IsServer() { return false; }
    bool IsPlaybackRecordingSession() { return playback; }
    void HandleUserInput(NEMessage*) {}
    long SendAMessage(NEMessage* m) {
        if (m->GetType() == kMessageLoadOrSaveGameResponse) replies.push_back(m);
        else m->Dereference();
        return 0;
    }
    static void RecordPlaybackCallback(NEMessage*, void*);
    static void LagReceiveLossCallback(NEMessage*, void*);
    void ProcessMessage(NEMessage*);
    void HandleMessage(NEMessage*);
    long ProcessUserInputMessage(NEMessage*, unsigned char, bool);
    long ProcessLocalUserInput(NEMessage*, unsigned char);
    long ack(long tick = 101) { return ProcessLocalUserInput(new EEMLoadOrSaveGameResponse(tick), kSlotServer); }
    long order(bool continuation = false) {
        auto* m = new NEMessage(kMessageSelectUnit);
        m->continuation = continuation;
        return ProcessLocalUserInput(m, kSlotServer);
    }
    void request(unsigned id, int tick) { LagReceiveLossCallback(new EEMLoadOrSaveGame(id, tick), this); }
    void GetNumberOfCTsProcessedInPhysics() {}
    void GetCurrentCommunicationsTick() {}
};
struct EEClient : NESynchronousClient { EEClient(); };
#include "constructors.inc"
#include "receive.inc"
NESynchronousClient* gCommunications;
struct NESynchronousServer : NESynchronousClient { void LogResponse(NEMessage*) { assert(false); } };
struct NEMessageManager {
    struct Entry {
        NEMessage* mMessage = nullptr;
        std::map<unsigned char, bool> mResponded{{3, false}};
        unsigned mOutstanding = 1;
    } mSentMessages[50];
    Lock lock, *mSentMessagesLock = &lock, *mSendThreadForceCTEvent = &lock;
    NEMessageManager* mServer = this;
    bool mForceCTWhenAllResponded = false;
    long LogResponse(NEMessage*);
};
using GE2DPoint = int;
using UString = std::string;
using UWideString = std::string;
static int writes, trims, errors;
static bool diskError;
long SaveGame(UString, int, bool, UString) { ++writes; return diskError ? 1 : 0; }
void TrimAutoSaves(UString, UString, int) { ++trims; }
const char* gSavedGameExtension = ".ees";
int gAutoSaveCount = 10, gLoadSaveErrorMessage = 0;
struct Devices {
    int mPosition = 0;
    void SetUseBufferedMovement(bool) {}
    void Refresh() {}
    void Update() {}
    void SetPosition(int) {}
    void CloseForm(void*) {}
    void DisplayMessage(int, int, void*, void*, bool) { ++errors; }
    Devices* GetCurrentPlayer() { return this; }
    unsigned char GetSlot() { return 3; }
} gWorld, *gMouse = &gWorld, *gISMouse = &gWorld, *gUserInterface = &gWorld, *gUIManager = &gWorld;
struct EEPhysics {
    Lock lock, *mSaveGameLock = &lock;
    unsigned mTicksToProcess = 0;
    std::vector<NEMessage*> mLoadSaveRequests;
    void ServeLoadSaveRequests();
} physics;
void EEMLoadOrSaveGame::Execute() { ++refs; physics.mLoadSaveRequests.push_back(this); }
#include "methods.inc"

int main() {
    EEClient c;
    for (int i = 0; i < 10; ++i) assert(c.order() == 0);
    assert(c.order() == 7);
    assert(c.mUserInputsThisSecond == 10 && c.mLastUserInputTime == 5000);
    long result = c.ack();
    if (result != 0 || c.replies.size() != 1) {
        fprintf(stderr, "Busy save reply returned %ld with %zu dispatches\n", result, c.replies.size());
        return 1;
    }
    assert(c.mUserInputsThisSecond == 10 && c.mLastUserInputTime == 5000);
    assert(c.order() == 7 && c.order(true) == 0 && c.order() == 7);
    auto* ack = static_cast<EEMLoadOrSaveGameResponse*>(c.replies[0]);
    assert(ack->from == 3 && ack->to == kSlotServer && ack->mTick == 101);
    EEClient idle;
    assert(idle.ack() == 0 && idle.replies.size() == 1);
    assert(idle.mUserInputsThisSecond == 0 && idle.mLastUserInputTime == 5000);
    NESynchronousClient generic;
    generic.mUserInputsThisSecond = 10;
    assert(generic.ack() == 7 && generic.replies.empty());
    for (unsigned elapsed : {999, 1000, 1001}) {
        now = 5000 + elapsed;
        EEClient busy;
        busy.mUserInputsThisSecond = 10;
        assert(busy.mLastUserInputTime == 5000);
        assert(busy.ack() == 0 && busy.replies.size() == 1);
        assert(busy.mUserInputsThisSecond == 10 && busy.mLastUserInputTime == 5000);
        if (elapsed <= 1000) {
            assert(busy.order() == 7);
            assert(busy.mUserInputsThisSecond == 10 && busy.mLastUserInputTime == 5000);
        } else {
            assert(busy.order() == 0);
            assert(busy.mUserInputsThisSecond == 0 && busy.mLastUserInputTime == now);
        }
        EEClient a, b;
        a.mUserInputsThisSecond = b.mUserInputsThisSecond = 9;
        assert(a.ack() == 0);
        assert(a.mUserInputsThisSecond == 9 && a.mLastUserInputTime == 5000);
        for (int i = 0; i != 15; ++i) assert(a.order(i == 3) == b.order(i == 3));
        assert(a.replies.size() == 1 && b.replies.empty());
    }
    now = 5000;
    c.mIsGamePaused = true;
    assert(c.ack() == 0 && c.replies.size() == 2);
    for (bool playback : {false, true}) {
        EEClient t;
        t.playback = playback;
        auto* r = new EEMLoadOrSaveGameResponse(101);
        r->available = playback;  // Exercise the two gates independently.
        int before = disposed;
        assert(t.ProcessLocalUserInput(r, kSlotServer) == 7 && t.replies.empty());
        assert(disposed == before + 1);
    }
    EEClient peer;
    gCommunications = &peer;
    peer.mUserInputsThisSecond = 10;
    NEMessageManager host;
    EEMLoadOrSaveGame first(103, 101), second(104, 101);
    host.mSentMessages[0].mMessage = &first;
    peer.request(103, 101);
    peer.request(103, 101);
    peer.request(102, 100);
    peer.request(103, 999);
    assert(physics.mLoadSaveRequests.size() == 1);
    physics.mTicksToProcess = 1;
    physics.ServeLoadSaveRequests();
    assert(!writes && peer.replies.empty());
    physics.mTicksToProcess = 0;
    physics.ServeLoadSaveRequests();
    peer.request(103, 101);
    assert(writes == 1 && trims == 1 && peer.replies.size() == 1);
    host.LogResponse(peer.replies.front());
    assert(host.mSentMessages[0].mOutstanding == 0);
    host.mSentMessages[1].mMessage = &second;
    peer.request(104, 101);
    peer.request(103, 101);
    assert(physics.mLoadSaveRequests.size() == 1 && peer.replies.size() == 1);
    assert(host.mSentMessages[1].mOutstanding == 1);
    physics.ServeLoadSaveRequests();
    assert(writes == 2 && trims == 2 && !errors && peer.replies.size() == 2);
    host.LogResponse(peer.replies.back());
    assert(host.mSentMessages[1].mOutstanding == 0);
    diskError = true;
    peer.request(105, 102);
    physics.ServeLoadSaveRequests();
    assert(errors == 1 && writes == 3 && peer.replies.size() == 3);
    assert(static_cast<EEMLoadOrSaveGameResponse*>(peer.replies.back())->mTick == 102);
    puts("Save completion passed: idle and busy input, expiry, pause, playback, unavailable input, duplicate, same tick and write failure.");
}
