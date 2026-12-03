// EEModTable: a db table in memory, changed by row and field name (new unit, not in the original game; EEModTable.h).
// The file forms are the ones Database/EEDataText.cpp writes (its CompileTable), read back here.
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>
#include <string>
#include <vector>

#include "platform/PlatString.h"
#include "ee/EEModManager.h"

#include "../Database/EEDataTextSpecs.h"
#include "EEModTable.h"

// A reader over the db file's bytes; mIsOK goes false at the first read past their end
struct EEModTableReader {
    EEModTableReader(const std::vector<unsigned char>& inData) : mData(inData), mAt(0), mIsOK(true) {}

    bool IsAtEnd() const { return this->mAt >= this->mData.size(); }
    uint32_t Read32()
    {
        if (this->mData.size() - this->mAt < 4) {
            this->mIsOK = false;
            this->mAt = this->mData.size();
            return 0;
        }
        uint32_t theValue;
        memcpy(&theValue, &this->mData[this->mAt], 4);
        this->mAt += 4;
        return theValue;
    }
    void ReadBytes(unsigned long inLength, std::vector<unsigned char>& outBytes)
    {
        if (this->mData.size() - this->mAt < inLength) {
            this->mIsOK = false;
            this->mAt = this->mData.size();
            outBytes.assign(inLength, 0);
            return;
        }
        outBytes.assign(this->mData.begin() + this->mAt, this->mData.begin() + this->mAt + inLength);
        this->mAt += inLength;
    }
    void ReadList(std::vector<uint32_t>& outList)
    {
        uint32_t theCount = this->Read32();
        outList.clear();
        for (uint32_t i = 0; i < theCount && this->mIsOK; i++)
            outList.push_back(this->Read32());
    }

    const std::vector<unsigned char>& mData;
    size_t mAt;
    bool mIsOK;
};

static void EEModPut32(std::vector<unsigned char>& outData, uint32_t inValue)
{
    unsigned char theBytes[4];
    memcpy(theBytes, &inValue, 4);
    outData.insert(outData.end(), theBytes, theBytes + 4);
}

static void EEModPutList(std::vector<unsigned char>& outData, const std::vector<uint32_t>& inList)
{
    EEModPut32(outData, (uint32_t)inList.size());
    for (size_t i = 0; i < inList.size(); i++)
        EEModPut32(outData, inList[i]);
}

// A lead string spec "Name", "Name[n]" or "A|B[n]" (n interleaved pairs) -> its names and count (0: a single string)
static void EEModLeadSpec(const char* inSpec, std::string& outFirst, std::string& outSecond, unsigned long& outCount)
{
    std::string theSpec = inSpec;
    size_t theBar = theSpec.find('|');
    size_t theBracket = theSpec.find('[');
    outCount = theBracket == std::string::npos ? 0 : strtoul(theSpec.c_str() + theBracket + 1, NULL, 10);
    outFirst = theSpec.substr(0, theBar != std::string::npos ? theBar : theBracket);
    outSecond = theBar != std::string::npos ? theSpec.substr(theBar + 1, theBracket - theBar - 1) : std::string();
}

// Where a lead string name's values are among a row's lead strings -> false when the table has no such name
static bool EEModFindLead(const EEDTTable* inSpec, const std::string& inName, unsigned long& outFirst,
                          unsigned long& outStride, unsigned long& outCount)
{
    unsigned long theAt = 0;
    for (unsigned long i = 0; i < inSpec->mLeadCount; i++) {
        std::string theFirst, theSecond;
        unsigned long theCount;
        EEModLeadSpec(inSpec->mLead[i], theFirst, theSecond, theCount);
        outStride = theSecond.empty() ? 1 : 2;
        outCount = theCount == 0 ? 1 : theCount;
        if (PlatStrICmp(theFirst.c_str(), inName.c_str()) == 0) {
            outFirst = theAt;
            return true;
        }
        if (!theSecond.empty() && PlatStrICmp(theSecond.c_str(), inName.c_str()) == 0) {
            outFirst = theAt + 1;
            return true;
        }
        theAt += outStride * outCount;
    }
    return false;
}

// The bytes one value of a field takes
static unsigned long EEModTypeSize(unsigned char inType)
{
    switch (inType) {
    case kEEDT_s8:
    case kEEDT_u8:
    case kEEDT_bool:
        return 1;
    case kEEDT_s16:
    case kEEDT_u16:
        return 2;
    default:
        return 4;
    }
}

static std::string EEModNumber(long inValue)
{
    char theText[32];
    sprintf(theText, "%ld", inValue);
    return theText;
}

EEModTable::EEModTable()
    : mSpec(NULL), mNextSerial(1), mIsChanged(false), mHasOwnLists(false), mHasOwnMarks(false)
{
}

const EEDTTable* EEModTable::FindSpec(const std::string& inName)
{
    for (unsigned long i = 0; i < kEEDTTableCount; i++) {
        if (PlatStrICmp(kEEDTTables[i].mName, inName.c_str()) == 0)
            return &kEEDTTables[i];
    }
    return NULL;
}

const char* EEModTable::GetTableName(unsigned long inIndex)
{
    return inIndex < kEEDTTableCount ? kEEDTTables[inIndex].mName : NULL;
}

unsigned long EEModTable::GetLeadCount() const
{
    unsigned long theTotal = 0;
    for (unsigned long i = 0; i < this->mSpec->mLeadCount; i++) {
        std::string theFirst, theSecond;
        unsigned long theCount;
        EEModLeadSpec(this->mSpec->mLead[i], theFirst, theSecond, theCount);
        theTotal += theCount == 0 ? 1 : (theSecond.empty() ? theCount : 2 * theCount);
    }
    return theTotal;
}

// The numbers a row may hold that its record has no place for (EEModTable::IsOwnNumber): the table's file stem and
// the field's name, as a script writes it, at the game's ids (ee/EEModManager.h, EEModOwnNumber), and whether
// stats_of / costs_of copies it (EEModTable::CopyStats; Art of Conquest's record's fields in the group its layout
// gives them, tools/eedata/overlay.py COPY_GROUPS: tools/mod_kinds.py check)
static const struct EEModOwnNumberField {
    const char* mTable;
    const char* mField;
    bool mIsStat;
} kModOwnNumbers[kModOwnNumberCount] = {
    {"dbobjects", "goal_queues", true},   // kModUnitGoalQueues: EEUnitClass::GetNumGoalQueues
    // kModUnitWorkRadius: EEIsInWorkReach, the radius a worker reaches the unit at (its body's)
    {"dbobjects", "work_radius", false},
    {"dbeffects", "run_on_load", false},   // kModEffectRunOnLoad: EEEventEffect::RunsOnLoad (Art of Conquest's record's field)
    {"dbobjects", "can_move_in_space", true},   // kModUnitInSpace: Art of Conquest's record's field (its accessor)
    {"dbobjects", "packed_type", false},   // kModUnitPackedType: the same
    {"dbobjects", "remains_type", false},  // kModUnitRemainsType: the same
    {"dbobjects", "has_special_attack", true},   // kModUnitSpecialAttack: the same
    {"dbtechtree", "computer_first_goal", false},   // kModTechComputerFirstGoal: EECPCivilizationManager::Update's first goal
};

const char* EEModGetOwnNumberName(EEModOwnNumber inNumber)
{
    return kModOwnNumbers[inNumber].mField;
}

bool EEModTable::IsOwnNumber(const std::string& inField) const
{
    for (unsigned long i = 0; i < kModOwnNumberCount; i++) {
        if (this->mName == kModOwnNumbers[i].mTable && inField == kModOwnNumbers[i].mField)
            return true;
    }
    return false;
}

long EEModTable::CopyStats(long inTo, long inFrom)
{
    long theCount = 0;
    const EEDTStruct* theStruct = this->mSpec->mRecord;
    for (unsigned long i = 0; i < theStruct->mFieldCount; i++) {
        const EEDTField& theField = theStruct->mFields[i];
        if (!theField.mIsStat)
            continue;
        const unsigned long theSize = theField.mType == kEEDT_str ? theField.mCount
            : EEModTypeSize(theField.mType) * theField.mCount * (theField.mType == kEEDT_pair_f32 ? 2 : 1);
        memcpy(&this->mRows[inTo].mRecord[theField.mOffset], &this->mRows[inFrom].mRecord[theField.mOffset], theSize);
        theCount++;
    }
    for (unsigned long i = 0; i < kModOwnNumberCount; i++) {
        if (!kModOwnNumbers[i].mIsStat || this->mName != kModOwnNumbers[i].mTable)
            continue;
        const std::string theField = kModOwnNumbers[i].mField;
        if (this->HasOwnNumber(inFrom, theField))
            this->mRows[inTo].mOwnNumbers[theField] = this->GetOwnNumber(inFrom, theField);
        else
            this->mRows[inTo].mOwnNumbers.erase(theField);
        theCount++;
    }
    if (theCount > 0)
        this->mIsChanged = true;
    return theCount;
}

bool EEModTable::HasOwnNumber(long inRow, const std::string& inField) const
{
    return this->mRows[inRow].mOwnNumbers.find(inField) != this->mRows[inRow].mOwnNumbers.end();
}

double EEModTable::GetOwnNumber(long inRow, const std::string& inField) const
{
    std::map<std::string, double>::const_iterator theNumber = this->mRows[inRow].mOwnNumbers.find(inField);
    return theNumber != this->mRows[inRow].mOwnNumbers.end() ? theNumber->second : 0.0;
}

bool EEModTable::Load(const EEDTTable* inSpec, const std::vector<unsigned char>& inData, std::string& outError)
{
    this->mSpec = inSpec;
    this->mName = inSpec->mName;
    this->mRows.clear();
    this->mIsChanged = false;
    const unsigned long theSize = inSpec->mRecord->mSize;
    const unsigned long theLeadCount = this->GetLeadCount();
    EEModTableReader theReader(inData);
    if (inSpec->mContainer == kEEDTC_techtree) {
        while (!theReader.IsAtEnd() && theReader.mIsOK) {
            uint32_t theNodes = theReader.Read32();
            for (uint32_t i = 0; i <= theNodes && theReader.mIsOK; i++) {
                Row theRow;
                theRow.mIsGroupHead = i == 0;
                theReader.ReadBytes(theSize, theRow.mRecord);
                theReader.ReadList(theRow.mList);
                this->mRows.push_back(theRow);
            }
        }
    } else if (inSpec->mContainer == kEEDTC_count || inSpec->mContainer == kEEDTC_lead) {
        uint32_t theCount = theReader.Read32();
        for (uint32_t i = 0; i < theCount && theReader.mIsOK; i++) {
            Row theRow;
            for (unsigned long k = 0; k < theLeadCount && theReader.mIsOK; k++) {
                std::vector<unsigned char> theText;
                theReader.ReadBytes(theReader.Read32(), theText);
                theRow.mLead.push_back(std::string(theText.begin(), theText.end()));
            }
            theReader.ReadBytes(theSize, theRow.mRecord);
            this->mRows.push_back(theRow);
        }
    } else {
        while (!theReader.IsAtEnd() && theReader.mIsOK) {
            Row theRow;
            theReader.ReadBytes(theSize, theRow.mRecord);
            if (inSpec->mContainer == kEEDTC_events)
                theReader.ReadList(theRow.mList);
            this->mRows.push_back(theRow);
        }
    }
    if (!theReader.mIsOK || !theReader.IsAtEnd()) {
        outError = this->mName + ": the db file is not this table's form (" + EEModNumber((long)inData.size()) +
                   " bytes, records of " + EEModNumber((long)theSize) + ")";
        this->mRows.clear();
        return false;
    }
    this->GetFieldNames(this->mFieldNames);
    this->mScriptNames.clear();
    for (size_t i = 0; i < this->mFieldNames.size(); i++)
        this->mScriptNames.push_back(MakeFieldName(this->mFieldNames[i]));
    for (unsigned long i = 0; i < kModOwnNumberCount; i++) {
        if (this->mName == kModOwnNumbers[i].mTable) {
            this->mFieldNames.push_back(kModOwnNumbers[i].mField);
            this->mScriptNames.push_back(kModOwnNumbers[i].mField);
        }
    }
    for (size_t i = 0; i < this->mRows.size(); i++)
        this->mRows[i].mSerial = this->mNextSerial++;
    return true;
}

long EEModTable::FindRowBySerial(unsigned long inSerial) const
{
    for (size_t i = 0; i < this->mRows.size(); i++) {
        if (this->mRows[i].mSerial == inSerial)
            return (long)i;
    }
    return -1;
}

void EEModTable::Save(std::vector<unsigned char>& outData) const
{
    outData.clear();
    const unsigned char theContainer = this->mSpec->mContainer;
    if (theContainer == kEEDTC_count || theContainer == kEEDTC_lead)
        EEModPut32(outData, (uint32_t)this->mRows.size());
    for (size_t i = 0; i < this->mRows.size(); i++) {
        const Row& theRow = this->mRows[i];
        if (theContainer == kEEDTC_techtree && theRow.mIsGroupHead) {
            uint32_t theNodes = 0;
            for (size_t k = i + 1; k < this->mRows.size() && !this->mRows[k].mIsGroupHead; k++)
                theNodes++;
            EEModPut32(outData, theNodes);
        }
        for (size_t k = 0; k < theRow.mLead.size(); k++) {
            EEModPut32(outData, (uint32_t)theRow.mLead[k].size());
            outData.insert(outData.end(), theRow.mLead[k].begin(), theRow.mLead[k].end());
        }
        outData.insert(outData.end(), theRow.mRecord.begin(), theRow.mRecord.end());
        if (theContainer == kEEDTC_events || theContainer == kEEDTC_techtree)
            EEModPutList(outData, theRow.mList);
    }
}

const EEDTField* EEModTable::FindField(const std::string& inField) const
{
    const EEDTStruct* theStruct = this->mSpec->mRecord;
    for (unsigned long i = 0; i < theStruct->mFieldCount; i++) {
        if (PlatStrICmp(theStruct->mFields[i].mName, inField.c_str()) == 0)
            return &theStruct->mFields[i];
    }
    return NULL;
}

bool EEModTable::IsListField(const std::string& inField) const
{
    return this->mSpec->mListName != NULL && PlatStrICmp(this->mSpec->mListName, inField.c_str()) == 0;
}

std::string EEModTable::GetRowName(long inRow) const
{
    static const char* const kNameFields[] = {"label", "mName"};
    for (int i = 0; i < 2; i++) {
        const EEDTField* theField = this->FindField(kNameFields[i]);
        if (theField == NULL || theField->mType != kEEDT_str)
            continue;
        const char* theText = (const char*)&this->mRows[inRow].mRecord[theField->mOffset];
        std::string theName(theText, strnlen(theText, theField->mCount));
        if (!theName.empty())
            return theName;
    }
    for (unsigned long i = 0; i < this->mSpec->mRowNameCount; i++) {
        if (this->mSpec->mRowNames[i].mRow == inRow)
            return this->mSpec->mRowNames[i].mName;
    }
    return "#" + EEModNumber(inRow);
}

long EEModTable::FindRow(const std::string& inName) const
{
    if (!inName.empty() && inName[0] == '#') {
        char* theEnd = NULL;
        long theRow = strtol(inName.c_str() + 1, &theEnd, 10);
        return (*theEnd == 0 && theEnd != inName.c_str() + 1 && theRow >= 0 && theRow < this->GetRowCount()) ? theRow : -1;
    }
    for (long i = 0; i < this->GetRowCount(); i++) {
        if (PlatStrICmp(this->GetRowName(i).c_str(), inName.c_str()) == 0)
            return i;
    }
    return -1;
}

void EEModTable::GetFieldNames(std::vector<std::string>& outNames) const
{
    outNames.clear();
    for (unsigned long i = 0; i < this->mSpec->mLeadCount; i++) {
        std::string theFirst, theSecond;
        unsigned long theCount;
        EEModLeadSpec(this->mSpec->mLead[i], theFirst, theSecond, theCount);
        outNames.push_back(theFirst);
        if (!theSecond.empty())
            outNames.push_back(theSecond);
    }
    for (unsigned long i = 0; i < this->mSpec->mRecord->mFieldCount; i++)
        outNames.push_back(this->mSpec->mRecord->mFields[i].mName);
    if (this->mSpec->mListName != NULL)
        outNames.push_back(this->mSpec->mListName);
}

std::string EEModTable::MakeFieldName(const std::string& inName)
{
    size_t theStart = 0;
    while (theStart < inName.size() && inName[theStart] == '_')
        theStart++;
    if (inName.size() - theStart >= 2 && inName[theStart] == 'm' &&
        (isupper((unsigned char)inName[theStart + 1]) || isdigit((unsigned char)inName[theStart + 1])))
        theStart++;
    std::string theName;
    for (size_t i = theStart; i < inName.size(); i++) {
        const unsigned char theChar = (unsigned char)inName[i];
        if (isupper(theChar) && i > theStart) {
            const unsigned char theBefore = (unsigned char)inName[i - 1];
            const bool theIsRunEnd =
                isupper(theBefore) && i + 1 < inName.size() && islower((unsigned char)inName[i + 1]);
            if (islower(theBefore) || isdigit(theBefore) || theIsRunEnd)
                theName += '_';
        }
        theName += (char)tolower(theChar);
    }
    return theName;
}

bool EEModTable::HoldsStringID(const std::string& inField)
{
    static const char kNameID[] = "NameID";
    const size_t theLength = sizeof(kNameID) - 1;
    return inField.find("String") != std::string::npos
           || (inField.size() > theLength && PlatStrICmp(inField.c_str() + inField.size() - theLength, kNameID) == 0);
}

std::string EEModTable::FindLayoutName(const std::string& inName) const
{
    for (size_t i = 0; i < this->mFieldNames.size(); i++) {
        if (PlatStrICmp(this->mFieldNames[i].c_str(), inName.c_str()) == 0)
            return this->mFieldNames[i];
    }
    for (size_t i = 0; i < this->mScriptNames.size(); i++) {
        if (this->mScriptNames[i] == inName)
            return this->mFieldNames[i];
    }
    return std::string();
}

long EEModTable::GetFieldCount(long inRow, const std::string& inField) const
{
    if (this->IsOwnNumber(inField))
        return 1;
    if (this->IsListField(inField))
        return (long)this->mRows[inRow].mList.size();
    unsigned long theFirst, theStride, theCount;
    if (EEModFindLead(this->mSpec, inField, theFirst, theStride, theCount))
        return (long)theCount;
    const EEDTField* theField = this->FindField(inField);
    if (theField == NULL)
        return -1;
    if (theField->mType == kEEDT_str)
        return 1;
    return theField->mType == kEEDT_pair_f32 ? theField->mCount * 2 : theField->mCount;
}

bool EEModTable::Get(long inRow, const std::string& inField, long inIndex, EEModValue& outValue,
                     std::string& outError) const
{
    const Row& theRow = this->mRows[inRow];
    const long theCount = this->GetFieldCount(inRow, inField);
    if (theCount < 0) {
        outError = "no field " + inField;
        return false;
    }
    if (inIndex < 0 || inIndex >= theCount) {
        outError = MakeFieldName(inField) + " has " + EEModNumber(theCount) + " value(s), there is no " +
                   EEModNumber(inIndex + 1) + ".";
        return false;
    }
    if (this->IsOwnNumber(inField)) {
        outValue = EEModValue(this->GetOwnNumber(inRow, inField));
        return true;
    }
    if (this->IsListField(inField)) {
        outValue = this->mSpec->mListSigned ? EEModValue((double)(int32_t)theRow.mList[inIndex])
                                            : EEModValue((double)theRow.mList[inIndex]);
        return true;
    }
    unsigned long theFirst, theStride, theLeadCount;
    if (EEModFindLead(this->mSpec, inField, theFirst, theStride, theLeadCount)) {
        outValue = EEModValue(theRow.mLead[theFirst + theStride * inIndex]);
        return true;
    }
    const EEDTField* theField = this->FindField(inField);
    const unsigned char* theAt = &theRow.mRecord[theField->mOffset];
    if (theField->mType == kEEDT_str) {
        outValue = EEModValue(std::string((const char*)theAt, strnlen((const char*)theAt, theField->mCount)));
        return true;
    }
    theAt += EEModTypeSize(theField->mType) * inIndex;
    double theNumber = 0.0;
    switch (theField->mType) {
    case kEEDT_s8: theNumber = *(const int8_t*)theAt; break;
    case kEEDT_u8:
    case kEEDT_bool: theNumber = *theAt; break;
    case kEEDT_s16: { int16_t theValue; memcpy(&theValue, theAt, 2); theNumber = theValue; break; }
    case kEEDT_u16: { uint16_t theValue; memcpy(&theValue, theAt, 2); theNumber = theValue; break; }
    case kEEDT_s32: { int32_t theValue; memcpy(&theValue, theAt, 4); theNumber = theValue; break; }
    case kEEDT_u32: { uint32_t theValue; memcpy(&theValue, theAt, 4); theNumber = theValue; break; }
    default: { float theValue; memcpy(&theValue, theAt, 4); theNumber = theValue; break; }
    }
    outValue = EEModValue(theNumber);
    return true;
}

bool EEModTable::Set(long inRow, const std::string& inField, long inIndex, const EEModValue& inValue,
                     std::string& outError)
{
    Row& theRow = this->mRows[inRow];
    const std::string theWhere = MakeFieldName(inField);
    const long theCount = this->GetFieldCount(inRow, inField);
    if (theCount < 0) {
        outError = "no field " + inField;
        return false;
    }
    if (inIndex < 0 || inIndex >= theCount) {
        outError = theWhere + " has " + EEModNumber(theCount) + " value(s), there is no " + EEModNumber(inIndex + 1) + ".";
        return false;
    }
    if (this->IsOwnNumber(inField)) {
        if (inValue.mIsText) {
            outError = theWhere + " takes a number";
            return false;
        }
        theRow.mOwnNumbers[inField] = inValue.mNumber;
        return true;
    }
    unsigned long theFirst, theStride, theLeadCount;
    const bool theIsLead = EEModFindLead(this->mSpec, inField, theFirst, theStride, theLeadCount);
    const EEDTField* theField = (theIsLead || this->IsListField(inField)) ? NULL : this->FindField(inField);
    const bool theIsText = theIsLead || (theField != NULL && theField->mType == kEEDT_str);
    if (theIsText != inValue.mIsText) {
        outError = theWhere + (theIsText ? " takes a text" : " takes a number");
        return false;
    }
    if (theIsLead) {
        theRow.mLead[theFirst + theStride * inIndex] = inValue.mText;
        this->mIsChanged = true;
        return true;
    }
    if (theIsText) {
        if (inValue.mText.size() >= theField->mCount) {
            outError = theWhere + " holds at most " + EEModNumber(theField->mCount - 1) + " characters";
            return false;
        }
        memset(&theRow.mRecord[theField->mOffset], 0, theField->mCount);
        memcpy(&theRow.mRecord[theField->mOffset], inValue.mText.data(), inValue.mText.size());
        this->mIsChanged = true;
        return true;
    }
    const double theNumber = inValue.mNumber;
    const unsigned char theType = theField != NULL ? theField->mType : (this->mSpec->mListSigned ? kEEDT_s32 : kEEDT_u32);
    double theLow = 0.0, theHigh = 0.0;
    switch (theType) {
    case kEEDT_s8: theLow = -128.0; theHigh = 127.0; break;
    case kEEDT_u8: theHigh = 255.0; break;
    case kEEDT_bool: theHigh = 1.0; break;
    case kEEDT_s16: theLow = -32768.0; theHigh = 32767.0; break;
    case kEEDT_u16: theHigh = 65535.0; break;
    case kEEDT_s32: theLow = -2147483648.0; theHigh = 2147483647.0; break;
    case kEEDT_u32: theHigh = 4294967295.0; break;
    default: break;
    }
    const bool theIsFloat = theType == kEEDT_f32 || theType == kEEDT_pair_f32;
    if (!theIsFloat && (theNumber != (double)(long long)theNumber || theNumber < theLow || theNumber > theHigh)) {
        char theText[64];
        sprintf(theText, "%.17g", theNumber);
        outError = theWhere + " takes a whole number from " + EEModNumber((long)theLow) + " to " +
                   (theType == kEEDT_u32 ? std::string("4294967295") : EEModNumber((long)theHigh)) + ", not " + theText;
        return false;
    }
    if (theField == NULL) {
        theRow.mList[inIndex] = this->mSpec->mListSigned ? (uint32_t)(int32_t)theNumber : (uint32_t)theNumber;
        this->mIsChanged = true;
        return true;
    }
    unsigned char* theAt = &theRow.mRecord[theField->mOffset + EEModTypeSize(theType) * inIndex];
    switch (theType) {
    case kEEDT_s8: *(int8_t*)theAt = (int8_t)theNumber; break;
    case kEEDT_u8:
    case kEEDT_bool: *theAt = (unsigned char)theNumber; break;
    case kEEDT_s16: { int16_t theValue = (int16_t)theNumber; memcpy(theAt, &theValue, 2); break; }
    case kEEDT_u16: { uint16_t theValue = (uint16_t)theNumber; memcpy(theAt, &theValue, 2); break; }
    case kEEDT_s32: { int32_t theValue = (int32_t)theNumber; memcpy(theAt, &theValue, 4); break; }
    case kEEDT_u32: { uint32_t theValue = (uint32_t)theNumber; memcpy(theAt, &theValue, 4); break; }
    default: { float theValue = (float)theNumber; memcpy(theAt, &theValue, 4); break; }
    }
    this->mIsChanged = true;
    return true;
}

bool EEModTable::ListAppend(long inRow, const std::string& inField, double inValue, std::string& outError)
{
    if (!this->IsListField(inField)) {
        outError = MakeFieldName(inField) + " is not a list that grows";
        return false;
    }
    this->mRows[inRow].mList.push_back(0);
    if (!this->Set(inRow, inField, (long)this->mRows[inRow].mList.size() - 1, EEModValue(inValue), outError)) {
        this->mRows[inRow].mList.pop_back();
        return false;
    }
    return true;
}

bool EEModTable::ListRemove(long inRow, const std::string& inField, double inValue, std::string& outError)
{
    if (!this->IsListField(inField)) {
        outError = MakeFieldName(inField) + " is not a list that grows";
        return false;
    }
    std::vector<uint32_t>& theList = this->mRows[inRow].mList;
    const uint32_t theValue = this->mSpec->mListSigned ? (uint32_t)(int32_t)inValue : (uint32_t)inValue;
    for (size_t i = 0; i < theList.size(); i++) {
        if (theList[i] == theValue) {
            theList.erase(theList.begin() + i);
            this->mIsChanged = true;
            return true;
        }
    }
    outError = MakeFieldName(inField) + " does not hold that value";
    return false;
}

bool EEModTable::SetList(long inRow, const std::string& inField, const std::vector<double>& inValues,
                         std::string& outError)
{
    if (!this->IsListField(inField)) {
        outError = MakeFieldName(inField) + " is not a list that grows";
        return false;
    }
    std::vector<uint32_t> theOld = this->mRows[inRow].mList;
    this->mRows[inRow].mList.assign(inValues.size(), 0);
    for (size_t i = 0; i < inValues.size(); i++) {
        if (!this->Set(inRow, inField, (long)i, EEModValue(inValues[i]), outError)) {
            this->mRows[inRow].mList = theOld;
            return false;
        }
    }
    this->mIsChanged = true;
    return true;
}

void EEModTable::SetOwnList(long inRow, const std::vector<long>& inList)
{
    this->mRows[inRow].mOwnList = inList;
    this->mRows[inRow].mHasOwnList = true;
    this->mHasOwnLists = true;
    this->mIsChanged = true;
}

void EEModTable::SetOwnMark(long inRow, bool inMark)
{
    this->mRows[inRow].mOwnMark = inMark;
    this->mRows[inRow].mHasOwnMark = true;
    this->mHasOwnMarks = true;
    this->mIsChanged = true;
}

long EEModTable::AddRow(long inFrom, long inBefore)
{
    Row theRow = this->mRows[inFrom];
    theRow.mIsGroupHead = false;
    theRow.mSerial = this->mNextSerial++;
    long theAt = inBefore;
    if (theAt < 0) {
        theAt = this->GetRowCount();
        if (this->mSpec->mContainer == kEEDTC_techtree) {
            theAt = inFrom + 1;
            while (theAt < this->GetRowCount() && !this->mRows[theAt].mIsGroupHead)
                theAt++;
        }
    }
    this->mRows.insert(this->mRows.begin() + theAt, theRow);
    this->mIsChanged = true;
    return theAt;
}

long EEModTable::AddGroup(long inFromHead)
{
    Row theRow = this->mRows[inFromHead];
    theRow.mIsGroupHead = true;
    theRow.mSerial = this->mNextSerial++;
    theRow.mHasOwnList = false;
    theRow.mOwnList.clear();
    theRow.mHasOwnMark = false;
    this->mRows.push_back(theRow);
    this->mIsChanged = true;
    return this->GetRowCount() - 1;
}

long EEModTable::CountGroups() const
{
    long theCount = 0;
    for (size_t i = 0; i < this->mRows.size(); i++) {
        if (this->mRows[i].mIsGroupHead)
            theCount++;
    }
    return theCount;
}

long EEModTable::FindFreeTechnologyID(long inHead) const
{
    EEModValue theValue;
    std::string theError;
    long theID = this->Get(inHead, "mFirstNodeID", 0, theValue, theError) ? (long)theValue.mNumber : 0;
    std::set<long> theTaken;
    long theHead = 0;
    for (long i = 0; i < this->GetRowCount(); i++) {
        if (this->mRows[i].mIsGroupHead)
            theHead = i;
        if (theHead == i || !this->Get(i, "mID", 0, theValue, theError))
            continue;
        theTaken.insert((long)theValue.mNumber);
        if (theHead == inHead && (long)theValue.mNumber >= theID)
            theID = (long)theValue.mNumber + 1;
    }
    while (theTaken.count(theID) != 0)
        theID++;
    return theID;
}

long EEModTable::FindGroupHead(long inRow) const
{
    while (inRow > 0 && !this->mRows[inRow].mIsGroupHead)
        inRow--;
    return inRow;
}

long EEModTable::MoveToGroup(long inRow, long inHead)
{
    Row theRow = this->mRows[inRow];
    unsigned long theHead = this->mRows[inHead].mSerial;
    this->mRows.erase(this->mRows.begin() + inRow);
    long theAt = this->FindRowBySerial(theHead) + 1;
    while (theAt < this->GetRowCount() && !this->mRows[theAt].mIsGroupHead)
        theAt++;
    this->mRows.insert(this->mRows.begin() + theAt, theRow);
    this->mIsChanged = true;
    return theAt;
}

void EEModTable::TakeBackRow(long inRow)
{
    this->mRows.erase(this->mRows.begin() + inRow);
}

void EEModTable::RemoveRow(long inRow)
{
    if (this->mSpec->mHole != NULL) {
        Row theEmpty;
        theEmpty.mIsGroupHead = this->mRows[inRow].mIsGroupHead;
        theEmpty.mSerial = this->mNextSerial++;   // (the row taken out is gone: handles on it must not find the empty one)
        theEmpty.mRecord.assign((const unsigned char*)this->mSpec->mHole,
                                (const unsigned char*)this->mSpec->mHole + this->mSpec->mRecord->mSize);
        theEmpty.mLead.assign(this->mRows[inRow].mLead.size(), std::string());
        this->mRows[inRow] = theEmpty;
    } else {
        this->mRows.erase(this->mRows.begin() + inRow);
    }
    this->mIsChanged = true;
}
