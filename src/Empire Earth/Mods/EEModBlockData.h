// EEModBlockData: the saved game's mods block written and read, byte by byte (new, not in the original game): the
// block's own parts (Mods/EEModSaveBlock.cpp) and the saved property store's (Mods/EEModProperties.cpp). Every number
// is a u32, low byte first; a text is a u32 length, then its bytes.
#ifndef EE_MODBLOCKDATA_H
#define EE_MODBLOCKDATA_H

#include <stdint.h>
#include <string.h>

#include <string>
#include <vector>

inline void EEModPut32(std::vector<unsigned char>& outData, uint32_t inValue)
{
    unsigned char theBytes[4];
    memcpy(theBytes, &inValue, 4);
    outData.insert(outData.end(), theBytes, theBytes + 4);
}

inline void EEModPutText(std::vector<unsigned char>& outData, const std::string& inText)
{
    EEModPut32(outData, (uint32_t)inText.size());
    outData.insert(outData.end(), inText.begin(), inText.end());
}

// A reader over the block's bytes; mIsOK goes false at the first read past their end
struct EEModBlockReader {
    EEModBlockReader(const std::vector<unsigned char>& inData) : mData(inData), mAt(0), mIsOK(true) {}

    uint32_t Read32()
    {
        if (this->mData.size() - this->mAt < 4) {
            this->mIsOK = false;
            return 0;
        }
        uint32_t theValue;
        memcpy(&theValue, &this->mData[this->mAt], 4);
        this->mAt += 4;
        return theValue;
    }
    void ReadBytes(std::vector<unsigned char>& outBytes)
    {
        uint32_t theLength = this->Read32();
        if (!this->mIsOK || this->mData.size() - this->mAt < theLength) {
            this->mIsOK = false;
            return;
        }
        outBytes.assign(this->mData.begin() + this->mAt, this->mData.begin() + this->mAt + theLength);
        this->mAt += theLength;
    }
    std::string ReadText()
    {
        std::vector<unsigned char> theBytes;
        this->ReadBytes(theBytes);
        return std::string(theBytes.begin(), theBytes.end());
    }

    const std::vector<unsigned char>& mData;
    size_t mAt;
    bool mIsOK;
};

#endif
