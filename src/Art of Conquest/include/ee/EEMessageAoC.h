// The messages only Art of Conquest sends: exchange resources at the market, go fanatic, just-in-time manufacturing,
// pack and unpack. Requires ee/EEMessage.h.
#ifndef EE_EEMESSAGEAOC_H
#define EE_EEMESSAGEAOC_H

// vtable 0x43dfec; sizeof 0x1c
class EEMExchangeResources : public EEMessage {
public:
    EEMExchangeResources(unsigned char* inData) { this->ImportMessage(inData); }
    // inline: COMDAT 0x26f94b after its first user EEUIFMGStatusButton::Command (type 0xae)
    EEMExchangeResources(unsigned char inIsSell, long inResourceType, unsigned char inFiveTimes)
        : EEMessage(kMessageExchangeResources, false), mIsSell(inIsSell), mResourceType(inResourceType), mFiveTimes(inFiveTimes) {}
    virtual void ExportMessage(unsigned char** outData, unsigned long& outSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inData);
    virtual bool IsResponse(NEMessage* inMessage);
    virtual void Execute();
    virtual char* GetMessageLabel() const;

    unsigned char mIsSell;                  // +0x10
    int32_t mResourceType;                  // +0x14
    unsigned char mFiveTimes;               // +0x18
};

// vtable 0x43dacc; sizeof 0x10
class EEMGoFanatic : public EEMessage {
public:
    EEMGoFanatic(unsigned char* inData) { this->ImportMessage(inData); }
    // inline: COMDAT 0x26f986 after its first user EEUIFMGStatusButton::Command (type 0xac)
    EEMGoFanatic() : EEMessage(kMessageGoFanatic, false) {}
    virtual void ExportMessage(unsigned char** outData, unsigned long& outSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inData);
    virtual bool IsResponse(NEMessage* inMessage);
    virtual void Execute();
    virtual char* GetMessageLabel() const;
};

// vtable 0x43d9c8; sizeof 0x10
class EEMJITManufacturing : public EEMessage {
public:
    EEMJITManufacturing(unsigned char* inData) { this->ImportMessage(inData); }
    // inline: COMDAT 0x26f9aa after its first user EEUIFMGStatusButton::Command (type 0xad)
    EEMJITManufacturing() : EEMessage(kMessageJITManufacturing, false) {}
    virtual void ExportMessage(unsigned char** outData, unsigned long& outSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inData);
    virtual bool IsResponse(NEMessage* inMessage);
    virtual void Execute();
    virtual char* GetMessageLabel() const;
};

// vtable 0x43d7c0; sizeof 0x14
class EEMPackUnpack : public EEMessage {
public:
    EEMPackUnpack(unsigned char* inData) { this->ImportMessage(inData); }
    // inline: COMDAT 0x26f9fb after its first user EEUIFMGStatusButton::Command (type 0xab)
    EEMPackUnpack(bool inPack) : EEMessage(kMessagePackUnpack, false), mPack(inPack) {}
    virtual void ExportMessage(unsigned char** outData, unsigned long& outSize);
    virtual unsigned long ExportSize();
    virtual void ImportMessage(unsigned char* inData);
    virtual bool IsResponse(NEMessage* inMessage);
    virtual void Execute();
    virtual char* GetMessageLabel() const;

    bool mPack;                             // +0x10 (pack)
};

#endif
