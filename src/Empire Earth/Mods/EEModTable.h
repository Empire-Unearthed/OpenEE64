// EEModTable: a db table held in memory as rows, so the mods can change it by row and field name before the game
// loads it (new unit, not in the original game). The layouts are the text tables' (Database/EEDataTextSpecs.h,
// generated from the record structs): a field here has the name the table's text form gives it, and the name a
// mod's script gives it, made from that one by one rule (MakeFieldName).
//
// A table is read from the db file's bytes (the .dat's, or a text table compiled: EEDbFindFile) and written back to
// the same form; a table nothing changed is written back byte for byte.
#ifndef EE_MODTABLE_H
#define EE_MODTABLE_H

#include <stdint.h>

#include <map>
#include <string>
#include <vector>

struct EEDTTable;
struct EEDTField;

// A field's value on its way in or out: a number or a text
class EEModValue {
public:
    EEModValue() : mIsText(false), mNumber(0.0) {}
    explicit EEModValue(double inNumber) : mIsText(false), mNumber(inNumber) {}
    explicit EEModValue(const std::string& inText) : mIsText(true), mNumber(0.0), mText(inText) {}

    bool mIsText;
    double mNumber;
    std::string mText;
};

class EEModTable {
public:
    EEModTable();

    // The table's layout by its file stem ("dbworld", any case) -> NULL when it is not a db table
    static const EEDTTable* FindSpec(const std::string& inName);
    // The db tables' file stems, by their place in the layouts -> NULL past the last
    static const char* GetTableName(unsigned long inIndex);

    // Reads the db file's bytes -> false with outError when they are not this table's form
    bool Load(const EEDTTable* inSpec, const std::vector<unsigned char>& inData, std::string& outError);
    // The db file's bytes of the table as it stands
    void Save(std::vector<unsigned char>& outData) const;

    const std::string& GetName() const { return this->mName; }
    bool IsChanged() const { return this->mIsChanged; }
    long GetRowCount() const { return (long)this->mRows.size(); }

    // A row by its name -> its index, -1 when there is none. A name is the row's own text (its `label` or `mName`
    // field), the layout's name for the row, or "#<index>"; letter case is ignored and the first row wins.
    long FindRow(const std::string& inName) const;
    // The row's name as FindRow takes it: its own text, the layout's name, else "#<index>"
    std::string GetRowName(long inRow) const;
    // A row's serial number: its own for as long as the table lives, whatever rows are added or taken out around it
    unsigned long GetRowSerial(long inRow) const { return this->mRows[inRow].mSerial; }
    // -> the row's index now, -1 when it was taken out
    long FindRowBySerial(unsigned long inSerial) const;

    // The names of the row's fields, in the layout's order (the table's trailing list last)
    void GetFieldNames(std::vector<std::string>& outNames) const;
    // A field's name for a mod's script, made from the layout's by one rule: a leading underscore and the member
    // prefix m are dropped, a word starts at a capital after a lower-case letter or a digit and at the last capital of
    // a run that a lower-case letter follows, all in lower case, the words joined by underscores; a digit stays on
    // the word before it (mIronCost -> iron_cost, mNameID -> name_id, mCost2 -> cost2)
    static std::string MakeFieldName(const std::string& inName);
    // Whether the field (by the layout's name) holds a string's id, which a script writes and reads as the string's
    // key (EEModStrings.cpp): String in its name, or the name ends in NameID in any case (mNameStringID, mStringTableID,
    // mNameID, mEraNameID). tools/mod_kinds.py check: each such field is one whole number of 32 bits.
    static bool HoldsStringID(const std::string& inField);
    // The field a script names, by the layout's name (any case) or by the name MakeFieldName makes of it -> the
    // layout's name, empty when the table has no such field. (No two fields of a table answer to one name:
    // tools/mod_kinds.py check.)
    std::string FindLayoutName(const std::string& inName) const;
    // How many values the field holds (1 for a plain field; the list's length for the trailing list) -> -1 when the
    // table has no such field
    long GetFieldCount(long inRow, const std::string& inField) const;
    // Whether the field is the table's trailing list, which grows and shrinks
    bool IsListField(const std::string& inField) const;
    // A field's value. The messages name the field (by its script's name), not the table or the row: the caller does.
    bool Get(long inRow, const std::string& inField, long inIndex, EEModValue& outValue, std::string& outError) const;
    bool Set(long inRow, const std::string& inField, long inIndex, const EEModValue& inValue, std::string& outError);
    // The table's trailing list of a row (the tech tree's parents, an event's effects): a value added at its end, or
    // its first value equal to inValue taken out (false: there was none)
    bool ListAppend(long inRow, const std::string& inField, double inValue, std::string& outError);
    bool ListRemove(long inRow, const std::string& inField, double inValue, std::string& outError);
    // The trailing list given whole (false: a value it cannot hold; the list is then as it was)
    bool SetList(long inRow, const std::string& inField, const std::vector<double>& inValues, std::string& outError);

    // A list of a row that the db file's form has no place for (the tech tree's prerequisites: its record has four
    // fields, the game holds a list of any length). Kept beside the row and handed to the game apart from the file
    // (EEModDatabase::GetPrerequisites).
    bool HasOwnList(long inRow) const { return this->mRows[inRow].mHasOwnList; }
    const std::vector<long>& GetOwnList(long inRow) const { return this->mRows[inRow].mOwnList; }
    void SetOwnList(long inRow, const std::vector<long>& inList);
    bool HasOwnLists() const { return this->mHasOwnLists; }
    // A row's own mark (a tech tree row has no epoch), which no field of the record holds
    bool HasOwnMark(long inRow) const { return this->mRows[inRow].mHasOwnMark; }
    bool GetOwnMark(long inRow) const { return this->mRows[inRow].mOwnMark; }
    void SetOwnMark(long inRow, bool inMark);
    bool HasOwnMarks() const { return this->mHasOwnMarks; }
    // A number of a row that the db file's form has no place for, which the game reads where the original had a
    // number in its code or an expansion's record a field (kModOwnNumbers, EEModTable.cpp: a unit's goal_queues and
    // work_radius, an effect's run_on_load). A field of the row to a script (read, written, copied with the row),
    // which reads 0 until a script gives it; the game then has its own rule. Handed to the game apart from the file
    // (EEModGetOwnNumber)
    bool IsOwnNumber(const std::string& inField) const;
    bool HasOwnNumber(long inRow, const std::string& inField) const;
    double GetOwnNumber(long inRow, const std::string& inField) const;

    // A script's stats_of / costs_of: the row inFrom's stats set on the row inTo, the fields the layout marks
    // (EEDTField::mIsStat, tools/eedata/overlay.py COPY_GROUPS: what the simulation does with the thing, not what it
    // is or how it looks) and the stats among the own numbers (one the source has none of is taken off) -> how many
    long CopyStats(long inTo, long inFrom);
    // A new row, a copy of inFrom, put before inBefore (-1: at the end; in the tech tree, at the end of inFrom's
    // epoch) -> its index
    long AddRow(long inFrom, long inBefore);
    // The tech tree: the row that heads inRow's group (its epoch's own row) / the row moved to the end of the group
    // inHead heads -> its new place
    long FindGroupHead(long inRow) const;
    long MoveToGroup(long inRow, long inHead);
    // The tech tree: a new group at the table's end, its head a copy of the head inFromHead, no rows under it ->
    // the new head's place; how many groups the table has
    long AddGroup(long inFromHead);
    long CountGroups() const;
    // The tech tree: the id a new technology of the group inHead takes, which no row has: the next after the group's
    // last (its epoch's first node id for an empty group)
    long FindFreeTechnologyID(long inHead) const;
    // Takes a row out. In a table whose rows are found by their place (it has an empty-row record), the row becomes
    // an empty row and the rows after it keep their places.
    void RemoveRow(long inRow);
    // A row AddRow has just made, taken back: the table is as it was before (where RemoveRow would leave an empty row
    // in its place)
    void TakeBackRow(long inRow);

private:
    struct Row {
        Row() : mIsGroupHead(false), mSerial(0), mHasOwnList(false), mHasOwnMark(false), mOwnMark(false) {}
        std::vector<unsigned char> mRecord;
        std::vector<std::string> mLead;     // the strings before the record (kEEDTC_lead)
        std::vector<uint32_t> mList;        // the list after it (kEEDTC_events, kEEDTC_techtree)
        bool mIsGroupHead;                  // the tech tree: an epoch's own record, its nodes follow
        unsigned long mSerial;
        bool mHasOwnList;                   // a script gave the row its own list
        std::vector<long> mOwnList;
        bool mHasOwnMark;                   // a script gave the row its own mark
        bool mOwnMark;
        std::map<std::string, double> mOwnNumbers;   // by field name, the numbers a script gave (IsOwnNumber)
    };

    const EEDTField* FindField(const std::string& inField) const;
    unsigned long GetLeadCount() const;

    const EEDTTable* mSpec;
    std::string mName;
    std::vector<std::string> mFieldNames;    // the layout's names (GetFieldNames) and a script's (MakeFieldName),
    std::vector<std::string> mScriptNames;   // place for place
    std::vector<Row> mRows;
    unsigned long mNextSerial;
    bool mIsChanged;
    bool mHasOwnLists;
    bool mHasOwnMarks;
};

#endif
