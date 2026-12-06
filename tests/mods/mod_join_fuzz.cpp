// The join package's readers under libFuzzer (include/ee/EEModJoinWire.h): any bytes a stranger could send, read as
// datagrams by a joining player's receiver and a host's offer, and read whole as a settings' section, a package and a
// lobby answer. A fault, a read or write out of bounds (AddressSanitizer), or a receiver whole with bytes that are not
// what its digest said stops the run. Built and run by `python -I tools/xbuild.py synctest --fuzz SECONDS`.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "ee/EEModSync.h"
#include "ee/EEModJoinWire.h"

class FuzzLink : public EEModJoinLink {
public:
    virtual bool Send(unsigned char* ioDatagram, unsigned long inSize) { return ioDatagram != NULL && inSize > 0; }
    virtual void Note(const std::string& inText) { (void)inText; }
};

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* inData, size_t inSize)
{
    // (the input as datagrams: each a 2-byte length, its bytes in a buffer of their own, so a read past them is seen)
    EEModJoinReceiver theReceiver;
    theReceiver.Expect();
    EEModJoinOffer theOffer("p", 7, std::string(3000, 'x'), 0);
    FuzzLink theLink;
    uint32_t theNow = 0;
    size_t theAt = 0;
    while (theAt + 2 <= inSize) {
        const size_t theWord = (size_t)inData[theAt] | ((size_t)inData[theAt + 1] << 8);
        const size_t theLength = theWord % (kJoinLongestDatagram + 8);
        theAt += 2;
        const size_t theTaken = theLength < inSize - theAt ? theLength : inSize - theAt;
        std::vector<unsigned char> theDatagram(inData + theAt, inData + theAt + theTaken);
        theAt += theTaken;
        theNow += 37;
        const unsigned char* theBytes = theDatagram.empty() ? NULL : &theDatagram[0];
        EEModJoinData theData;
        if (theBytes != NULL && EEModParseJoinData(theBytes, (unsigned long)theTaken, theData) &&
            theData.mSize + kJoinDataHeader != theTaken)
            abort();
        // (as the game's hook: a datagram of the kind DATA taken, malformed or not; any other a moment to ask)
        if (theTaken >= 2 && theBytes[1] == kJoinDataType)
            theReceiver.TakeDatagram(theBytes, (unsigned long)theTaken, theNow, theLink);
        else
            theReceiver.Pump(theNow, theLink);
        EEModJoinAsk theAsk;
        if (theBytes != NULL && EEModParseJoinAsk(theBytes, (unsigned long)theTaken, theAsk))
            theOffer.OnAsk(theAsk, theNow, theLink);
        if (theReceiver.mState == EEModJoinReceiver::kReceiving && theReceiver.mBytes.size() != theReceiver.mTotal)
            abort();
        if (theReceiver.mState == EEModJoinReceiver::kWhole &&
            (theReceiver.mBytes.size() != theReceiver.mTotal ||
             EEModSyncDigest(theReceiver.mBytes.data(), theReceiver.mBytes.size()) != theReceiver.mDigest))
            abort();
    }
    if (theOffer.mServed > theOffer.GetBudget() + kJoinWindow)
        abort();
    // (the input whole, as each of the other readers takes it)
    const std::string theWhole((const char*)inData, inSize);
    std::vector<EEModJoinSetting> theSettings;
    std::string theWhy;
    if (EEModDecodeJoinSettings(theWhole, theSettings, theWhy)) {
        std::vector<std::string> theLeftOut;
        if (EEModEncodeJoinSettings(theSettings, theLeftOut) != theWhole || !theLeftOut.empty())
            abort();
    }
    std::string theSection, theFiles;
    if (EEModSplitJoinPackage(theWhole, theSection, theFiles, theWhy) &&
        (4 + theSection.size() + theFiles.size() != inSize || theSection.size() > kLongestSettingsSection))
        abort();
    bool thePackage = false;
    std::vector<unsigned char> theReply(inData, inData + inSize);
    EEModParseJoinReply(theReply.empty() ? NULL : &theReply[0], (unsigned long)theReply.size(), thePackage);
    return 0;
}
