"""Hand-maintained knowledge the source structs do not carry (docs/DATA_FORMATS.md is the evidence for each entry).

specgen.py combines this with the record structs parsed from the sources into specs.json. Nothing here repeats a
field layout the source defines: the struct name points at the source, DEFAULTS and HOLES give the values the
importer writes where the text has none, and the TABLES rows describe each file's container.
"""

# Source files of the on-disk record structs (relative to the repository root).
STRUCT_SOURCES = {
    'EEUnitClassRecord': 'include/ee/EEUnitClassRecord.h',
    'EEGraphicObjectRecord': 'src/Empire Earth/Data Pre-Loading Thread/EEGraphicObject.cpp',
    'EESoundRecord': 'src/Empire Earth/Data Pre-Loading Thread/EESoundObject.cpp',
    'EEGraphicEffectRecord': 'src/Empire Earth/Data Pre-Loading Thread/EEGraphicEffect.cpp',
    'EEMusicRecord': 'src/Empire Earth/Data Pre-Loading Thread/EEMusicObject.cpp',
    'EEWorldTableEntry': 'include/ee/EEDatabaseTables.h',
    'EEDamageTableRecord': 'src/Empire Earth/Database/EETerrainTypeTable.cpp',
    'EETerrainTypeRecord': 'src/Empire Earth/Database/EETerrainTypeTable.cpp',
    'EEButtonRecord': 'src/Empire Earth/Database/EEButtonObject.cpp',
    'EETechTreeRecord': 'include/ee/EETechTreeRecord.h',
    'EEEventEffect': 'include/ee/EEEvent.h',
    'EEAnimalRecord': 'src/Empire Earth/Database/EEAnimal.cpp',
    'EEColorTableRecord': 'src/Empire Earth/Database/EEColorTable.cpp',
    'EEAIUnitTargetingRecord': 'src/Empire Earth/Database/EEAIUnitTargetingTable.cpp',
    'EETerrainRecord': 'src/Empire Earth/Database/EETerrainTable.cpp',
    'EECliffTerrainRecord': 'src/Empire Earth/Database/EETerrainTable.cpp',
    'EECivPower': 'Mod/ee/EECivPowersManager.h',   # Art of Conquest's alone: its mod's native module's header
    'EECivilizationCategoryEntry': 'include/ee/EECivilizationManager.h',
    'EECivilizationEntry': 'include/ee/EECivilizationManager.h',
    'EEToHitRecord': 'src/Empire Earth/Database/EEUnitBehavior.cpp',
    'EEUnitBehaviorRecord': 'src/Empire Earth/Database/EEUnitBehavior.cpp',
    'EECalamityData': 'include/ee/EECalamityClass.h',
    'EEUnitSetRecord': 'src/Empire Earth/Empire Earth/EEUnitSetManager.cpp',
    'EEAreaEffectData': 'include/ee/EEAreaEffectTemplate.h',
    'EEUCUpgradeRecord': 'src/Empire Earth/Database/EEUCUpgradeTable.cpp',
    'EECPBehavior': 'include/ee/EECPBehavior.h',
    'EEGameVariantData': 'include/ee/EEGameVariant.h',
    'EEStartingResourcesRecord': 'src/Empire Earth/Database/EEStartingResources.cpp',
    'EEAmbientSoundRecord': 'include/ee/EEAmbientSound.h',
    'UIDbControl': 'src/Low-Level Engine/User Interface/UIControlsTable.cpp',
    'UIDbDataBackgrounds': 'include/lle/UIBackgroundTable.h',
    'UIDbDataForms': 'include/lle/UIForm.h',
    'UIDbDataEvents': 'src/Low-Level Engine/User Interface/UIEvent.cpp',
    'UIDbDataFonts': 'src/Low-Level Engine/User Interface/UIFontTable.cpp',
    'UIDbDataHotKeys': 'src/Low-Level Engine/User Interface/UIHotKey.cpp',
}

# The two games (tools/game_switch.py; specgen.py makes one spec for each). What only Art of Conquest has:
AOC_TABLES = ('dbcivpowers',)

# Sizes for structs whose source states the size in a comment instead of a static_assert (none now).
COMMENT_SIZES = {}

# Records with no source struct (loaded field by field). Fields: (name, type, count, class).
VIRTUAL_STRUCTS = {
    # dbevents.dat row head; the u32 effect count and the effect list follow (EEEvent::LoadEvents reads the name into
    # a local it never uses, the id into EEEvent::mID, which is private and read by nothing)
    'EEEventRow': [('mLabel', 'str', 100, 'label'), ('mUnusedID', 'raw', 4, 'unused')],
}

# A record whose file holds fewer of its last array than the struct the game keeps (game -> struct -> (the array, the
# source's constant of the file's count, of the file's record size)): the file's record is the struct's first bytes.
# Empire Earth's dbcivilization.dat holds 37 levels a category (EECivilizationManager::Load reads
# kCivilizationRecordSize bytes a record), the entry 60 in both games (Art of Conquest's record).
FILE_ARRAYS = {
    'ee': {'EECivilizationCategoryEntry': ('mLevels', 'kCivilizationRecordLevels', 'kCivilizationRecordSize')},
}

# Tables: file stem (inside db\ of data.ssa) -> container and text form.
#   container: 'count'    u32 count + records
#              'lead'     u32 count + per record the 'lead' strings (u32 length + bytes, no NUL), then the record
#              'fixed'    records only, no count (the loader reads a fixed number)
#              'events'   rows of EEEventRow + u32 n + n x s32 until the end of the file
#              'techtree' epoch blocks until the end: u32 nodeCount, epoch record + list, nodeCount x (record + list)
#   lead: names of the leading strings, in file order; 'Name[14]' expands to a list of 14 strings, 'A|B[14]' is a
#         pair of interleaved lists (A0, B0, A1, B1, ...).
#   list: name of the trailing u32-counted list (events, techtree) and its element type.
#   fixed_rows: the row count the loader expects (export warns when the file differs; import writes what it has).
# dbrandommap.dat (mis-framed by EERandomMapTable::Load: every record is thrown away) and dbterraingraytextures.dat
# (no AoC code opens it) have no text form: the game reads nothing of them.
TABLES = {
    'dbaiunittargeting': dict(struct='EEAIUnitTargetingRecord', container='count', format='csv', fixed_rows=3),
    'dbambientsounds': dict(struct='EEAmbientSoundRecord', container='count', format='csv'),
    'dbanimals': dict(struct='EEAnimalRecord', container='count', format='csv'),
    'dbareaeffect': dict(struct='EEAreaEffectData', container='count', format='csv'),
    'dbbuttons': dict(struct='EEButtonRecord', container='count', format='csv'),
    'dbcalamity': dict(struct='EECalamityData', container='count', format='csv'),
    'dbcivilization': dict(struct='EECivilizationCategoryEntry', container='count', format='yaml'),
    'dbcivpowers': dict(struct='EECivPower', container='count', format='csv'),
    'dbcliffterrain': dict(struct='EECliffTerrainRecord', container='count', format='csv'),
    'dbcolortable': dict(struct='EEColorTableRecord', container='count', format='csv'),
    'dbcpbehavior': dict(struct='EECPBehavior', container='count', format='csv'),
    'dbeffects': dict(struct='EEEventEffect', container='fixed', format='csv', fixed_rows=2000),
    'dbevents': dict(struct='EEEventRow', container='events', format='yaml', list=('effects', 's32'),
                     fixed_rows=1500),
    'dbfamily': dict(struct='EEDamageTableRecord', container='count', format='csv'),
    'dbgamevariant': dict(struct='EEGameVariantData', container='count', format='csv'),
    'dbgfxeffects': dict(struct='EEGraphicEffectRecord', container='count', format='csv'),
    'dbgraphics': dict(struct='EEGraphicObjectRecord', container='lead', format='yaml',
                       lead=['rowName', 'mFileName', 'mTextureName', 'mTextureNames|mModelNames[14]',
                             'mShadowModelName', 'mShadowTextureName']),
    'dbmusic': dict(struct='EEMusicRecord', container='count', format='csv'),
    'dbobjects': dict(struct='EEUnitClassRecord', container='count', format='yaml'),
    'dbpremadecivs': dict(struct='EECivilizationEntry', container='count', format='csv'),
    'dbsounds': dict(struct='EESoundRecord', container='lead', format='csv', lead=['mSampleName']),
    'dbstartingresources': dict(struct='EEStartingResourcesRecord', container='count', format='csv'),
    'dbtechtree': dict(struct='EETechTreeRecord', container='techtree', format='yaml', list=('parents', 'u32')),
    'dbterrain': dict(struct='EETerrainRecord', container='lead', format='csv', lead=['mTextureName']),
    'dbterraintype': dict(struct='EETerrainTypeRecord', container='count', format='csv'),
    'dbuiback': dict(struct='UIDbDataBackgrounds', container='count', format='csv'),
    'dbuicontrolevents': dict(struct='UIDbDataEvents', container='count', format='csv'),
    'dbuicontrols': dict(struct='UIDbControl', container='count', format='csv'),
    'dbuifonts': dict(struct='UIDbDataFonts', container='count', format='csv'),
    'dbuiformevents': dict(struct='UIDbDataEvents', container='count', format='csv'),
    'dbuiforms': dict(struct='UIDbDataForms', container='count', format='csv'),
    'dbuihotkey': dict(struct='UIDbDataHotKeys', container='count', format='csv'),
    'dbunitbehavior': dict(struct='EEUnitBehaviorRecord', container='count', format='csv'),
    'dbunitset': dict(struct='EEUnitSetRecord', container='count', format='csv'),
    'dbupgrade': dict(struct='EEUCUpgradeRecord', container='count', format='csv'),
    'dbweapontohit': dict(struct='EEToHitRecord', container='count', format='csv', fixed_rows=6),
    'dbworld': dict(struct='EEWorldTableEntry', container='count', format='csv'),
}


# Values the importer writes into fields the text does not carry (struct -> {member: value}); every other unread
# byte is zero. The unread effect slots of dbobjects are effect row numbers whose media the class still loads: -1
# (none) keeps it from loading effect row 0 for every unit.
DEFAULTS = {
    'EEUnitClassRecord': {**{f'mUnusedEffect{k}': -1 for k in range(1, 9)}, 'mUnusedFireTrailEffect': -1},
}

# Hole rows: positions the text does not list. The importer writes the table's hole record there: DEFAULTS, then
# these values (table -> {field: value}: the database's empty-row values, i.e. what the retail hole rows hold in the
# fields the game reads, so a hole loads exactly as before); everything else zero, lead strings empty, lists empty.
# Generated once from each game's retail data (eedata.py --game G holes prints it); check.py proves it against the
# retail holes. Empire Earth's hole rows are not filled like Art of Conquest's: some of their values are whatever the
# converter's memory held.
HOLES = {
    'dbbuttons': {
        'mID': -1, 'mHotKey': -1},
    'dbeffects': {
        'mUnitClass': -1, 'mNewUnitClass': -1, 'mUnitSet': -1, 'mKind': -1, 'mMediaIndex': -1, 'mTechnology':
        -1, 'mAttribute': -1, 'mSoundID': -1, 'mButton': -1, 'mAreaEffect': -1},
    'dbobjects': {
        'mFamily': -1, 'mUnitType': -1, 'mWeapon': -1, 'mProjectileType': -1, 'mAmmoType': -1, 'mCategory': -1,
        'mButton': -1, 'mGraphic': -1, 'mFarmGatherTime': 1.0684353469942374e+34, 'mCreationSound': -1,
        'mAcknowledgeSound1': -1, 'mAcknowledgeSound2': -1, 'mSelectionSound1': -1, 'mSelectionSound2': -1,
        'mDeathSound': -1, 'mCommand0': -1, 'mCommand1': -1, 'mCommand2': -1, 'mCommand3': -1, 'mCommand4': -1,
        'mCommand5': -1, 'mCommand6': -1, 'mCommand7': -1, 'mCommand8': -1, 'mCanSetRallyPoint': 1,
        'mIsPlayerPlaceable': 1, 'mDeathEffect': -1, 'mDamageEffect': -1, 'mMuzzleFlashEffect': -1,
        'mTrailEffect': -1, 'mRippleEffect': -1, 'mSplashEffect': -1, 'mHealEffect': -1, 'mImpactSparksEffect':
        -1, 'mImpactBloodEffect': -1, 'mAttachedEffect': -1, 'mCreationEffect': -1, 'mSpecialAttackEffect': -1,
        'mShotEffect': -1, 'mLeprosyEffect': -1, 'mPlagueEffect': -1, 'mMoraleEffect': -1, 'mPulseCannonEffect':
        -1, 'mBattleCryEffect': -1, 'mShellHoleEffect': -1, 'mBloodStainEffect': -1, 'mCanMoveOnLand': 1,
        'mCanMoveOnDeepWater': 1, 'mCanMoveOnRock': 1, 'mCanMoveOnTerrainType3': 1, 'mCanMoveOnMud': 1,
        'mCanEnterFortresses': 1, 'mCanMoveOnRoughGrass': 1, 'mCanMoveOnTerrainType7': 1, 'mCanMoveOnPavement':
        1, 'mCanMoveOnCliffs': 1, 'mCanMoveOnShallowWater': 1, 'mCanMoveOnSand': 1, 'mIsDefenseUnit': 48,
        'mAreaEffectTemplate0': -1, 'mAreaEffectTemplate1': -1, 'mAreaEffectTemplate2': -1,
        'mAreaEffectTemplate3': -1, 'mGarrisonTechnology': -1, 'mTechnology': 100000, 'mBlocksTile': 1,
        'mCanEnterCarriers': 252, 'mCanGarrison': 255, 'mAttributes': 4294967295},
    'dbtechtree': {
        'mObsoleteEpoch': 14, 'mResearchedEvent': -1, 'mObsoleteEvent': -1, 'mUnitClass': -1, 'mButton': 1,
        'mFirstNodeID': 1240540},
    'dbterrain': {
        'mID': -1},
    'dbuiback': {
        'mOpacity': 1.0, 'mBackgroundID': 4294967295, 'mFormID': 4294967295, 'mDrawPriority': 1},
    'dbuicontrols': {
        'mBackgroundOpacity': 1.0, 'mTextBoxOpacity': 1.0, 'mScrollBarBgOpacity': 1.0, 'mID': -1,
        'mControlType': 4294967295, 'mStringTableBegin': -1, 'mStringTableEnd': -1},
}

# Art of Conquest's hole rows (its whole table)
AOC_HOLES = {
    'dbareaeffect': {
        'mID': -1},
    'dbbuttons': {
        'mID': -1, 'mHotKey': -1},
    'dbeffects': {
        'mUnitClass': -1, 'mNewUnitClass': -1, 'mUnitSet': -1, 'mKind': -1, 'mMediaIndex': -1, 'mTechnology':
        -1, 'mAttribute': -1, 'mSoundID': -1, 'mButton': -1, 'mAreaEffect': -1},
    'dbgfxeffects': {
        'mID': -1, 'mKind': -1, 'mTagPointKind': -1, 'mMediaIndex': -1, 'mStartSize': 1.0, 'mHeight': 1.0,
        'mLinkedEffectIndex1': -1, 'mLinkedEffectIndex2': -1, 'mLinkedEffectIndex3': -1},
    'dbgraphics': {
        'mSound1Index0': 4294967295, 'mSound2Index0': 4294967295, 'mSound1Index13': 4294967295,
        'mSound2Index13': 4294967295, 'mSound1Index7': 4294967295, 'mSound2Index7': 4294967295, 'mSound1Index8':
        4294967295, 'mSound2Index8': 4294967295, 'mSound1Index12': 4294967295, 'mSound2Index12': 4294967295,
        'mSound1Index11': 4294967295, 'mSound2Index11': 4294967295, 'mSound1Index9': 4294967295,
        'mSound2Index9': 4294967295, 'mSound1Index10': 4294967295, 'mSound2Index10': 4294967295,
        'mSound1Index6': 4294967295, 'mSound2Index6': 4294967295, 'mSound1Index3': 4294967295, 'mSound2Index3':
        4294967295, 'mSound1Index1': 4294967295, 'mSound2Index1': 4294967295, 'mSound1Index2': 4294967295,
        'mSound2Index2': 4294967295, 'mKind': -1, 'mOpacity': 1.0},
    'dbobjects': {
        'mFamily': -1, 'mUnitType': -1, 'mWeapon': -1, 'mProjectileType': -1, 'mAmmoType': -1, 'mCategory': -1,
        'mButton': -1, 'mGraphic': -1, 'mCreationSound': -1, 'mAcknowledgeSound1': -1, 'mAcknowledgeSound2': -1,
        'mSelectionSound1': -1, 'mSelectionSound2': -1, 'mDeathSound': -1, 'mCommand0': -1, 'mCommand1': -1,
        'mCommand2': -1, 'mCommand3': -1, 'mCommand4': -1, 'mCommand5': -1, 'mCommand6': -1, 'mCommand7': -1,
        'mCommand8': -1, 'mCanSetRallyPoint': 1, 'mIsPlayerPlaceable': 1, 'mDeathEffect': -1, 'mDamageEffect':
        -1, 'mMuzzleFlashEffect': -1, 'mTrailEffect': -1, 'mRippleEffect': -1, 'mSplashEffect': -1,
        'mHealEffect': -1, 'mImpactSparksEffect': -1, 'mImpactBloodEffect': -1, 'mAttachedEffect': -1,
        'mCreationEffect': -1, 'mSpecialAttackEffect': -1, 'mShotEffect': -1, 'mLeprosyEffect': -1,
        'mPlagueEffect': -1, 'mMoraleEffect': -1, 'mPulseCannonEffect': -1, 'mBattleCryEffect': -1,
        'mShellHoleEffect': -1, 'mBloodStainEffect': -1, 'mCanMoveOnLand': 1, 'mCanMoveOnDeepWater': 1,
        'mCanMoveOnRock': 1, 'mCanMoveOnTerrainType3': 1, 'mCanMoveOnMud': 1, 'mCanEnterFortresses': 1,
        'mCanMoveOnRoughGrass': 1, 'mCanMoveOnTerrainType7': 1, 'mCanMoveOnPavement': 1, 'mCanMoveOnCliffs': 1,
        'mCanMoveOnShallowWater': 1, 'mCanMoveOnSand': 1, 'mAreaEffectTemplate0': -1, 'mAreaEffectTemplate1':
        -1, 'mAreaEffectTemplate2': -1, 'mAreaEffectTemplate3': -1, 'mGarrisonTechnology': -1, 'mTechnology':
        100000, 'mBlocksTile': 1, 'mAttributes': 4294967295},
    'dbtechtree': {
        'mObsoleteEpoch': 15, 'mResearchedEvent': -1, 'mObsoleteEvent': -1, 'mUnitClass': -1, 'mButton': 1,
        'mAvailableWithEpoch': 1, 'mResearchedWithEpoch': 1},
    'dbterrain': {
        'mID': -1},
    'dbuiback': {
        'mOpacity': 1.0, 'mBackgroundID': 4294967295, 'mFormID': 4294967295, 'mDrawPriority': 1},
    'dbuicontrolevents': {
        'mEventID': -1, 'mOwnerID': 4294967295, 'mEventType': 4294967295},
    'dbuicontrols': {
        'mBackgroundOpacity': 1.0, 'mTextBoxOpacity': 1.0, 'mScrollBarBgOpacity': 1.0, 'mID': -1,
        'mControlType': 4294967295, 'mStringTableBegin': -1, 'mStringTableEnd': -1},
    'dbuiforms': {
        'mFormID': -1, 'mHelpTextTimeDelay': 1},
    'dbunitset': {
        'mID': -1, 'mFamilies': 4294967295, 'mUnitTypes': -1, 'mIncludedSet': -1, 'mExcludedSet': -1},
}

# Art of Conquest's dbworld (Empire Earth's readers of the table were not surveyed: its text carries every row and
# every value, without names).
# dbworld: the constants by row (names from their readers, docs/DATA_FORMATS.md 3.12; the reader of each is noted).
# Value letters: F mFloatValue, F2 mFloatValue2, L mLongValue, L2 mLongValue2: the values the game reads (the text
# leaves the others empty). Rows not listed have no reader: the text leaves them out, the importer writes zeros.
WORLD_ROWS = {
    21: ('conversionsStatisticMax', 'L'),       # the "max" of the statistics' conversions n/max (EEUIFMGGStatistics)
    22: ('gatherersPerResourceMax', 'L'),       # -> EEPlayer::mMiningLimit: gatherers on one resource (EEPlayer::Reset)
    25: ('chatLogDisplayTime', 'L'),            # chat log entry lifetime, ms (x2 notices, x3 console; EEUserInterface)
    26: ('unitLimitRange', 'L L2'),             # smallest / largest unit limit choice, step 50 (EEGameOptions, lobby)
    27: ('unitLimitDefault', 'L'),              # EEGameOptions::SetDefaults mUnitLimit
    34: ('wonderVictoryTime', 'L'),             # wonder victory countdown, s (EEVCWonder; EECPIntelligence's percentage)
    35: ('areaConversionRadius', 'F'),          # extra conversions around a converted unit (wonder power 1; priests)
    36: ('wonderPopulationBonus', 'F F2'),      # population limit fraction added / removed (EEWorld::ApplyShareBonus)
    37: ('wonderHealAmount', 'L'),              # heal per interval of wonder power 6 (EEPlayer::UpdatePlayer)
    42: ('gameSpeedDefault', 'F'),              # -> gGameStateGameSpeed (EEWorldTable::Load)
    43: ('gameSpeedRange', 'F F2'),             # lowest / highest in-game speed (EEUIEMGChangeGameSpeed)
    44: ('gameSpeedStep', 'F'),                 # speed change per key press (EEUIEMGChangeGameSpeed)
    45: ('deleteRefundFactor', 'F'),            # cost share refunded for a deleted unfinished unit (EEMKillUnit)
    46: ('conversionFaithCost', 'L'),           # faith a conversion costs (EEUCBasicPriest, EEGetConversionCost)
    47: ('unitImprovementPointsMax', 'L'),      # cap on a unit type's improvement points (EEPlayer::CanImprove)
    48: ('startingCitizensDefault', 'L'),       # -> mStartingCitizens / mMaxStartingCitizens (EEServer, EEPlayer)
    49: ('groupSpeedCapFactor', 'F'),           # -> EEActiveGroup::mCapFactor: x the slowest unit's speed
    50: ('wonderHitPointBonus', 'F'),           # hit points added by wonder power 2 (EEPlayer::AddWonderPower)
    51: ('wonderHealEpochFactor', 'F'),         # heal growth per epoch step (EEPlayer::UpdatePlayer)
    52: ('wonderHealEpochStep', 'L'),           # epochs per heal step (EEPlayer::UpdatePlayer)
    53: ('highGroundHeight', 'F'),              # x tile height: counts as high ground (EEUnitClass::GetElevationFactor)
    54: ('lowGroundHeight', 'F'),               # x tile height: counts as low ground (EEUnitClass::GetElevationFactor)
    55: ('highGroundAttackFactor', 'F'),        # attack factor from high ground (+ the player's bonus)
    56: ('lowGroundAttackFactor', 'F'),         # attack factor from low ground
    **{57 + k: (f'improvementTime{n}', 'L L2') for k, n in enumerate(   # first level / later levels, ms
        ['AreaEffect', 'Attack', 'ArrowArmor', 'GunArmor', 'LaserArmor', 'MissileArmor', 'PierceArmor',
         'ShockArmor', 'FlightTimeOrPower', 'HitPoints', 'Leadership', 'Range', 'Repair', 'Kind13', 'Speed',
         'Transport'])},                        # (EEPlayer::AdvanceImprovement: improvement kind + 57)
    74: ('wonderSightRadius', 'F'),             # sight around a wonder with bonus 3 (EEComplexUnit::SightOn/SightOff)
    75: ('refusalMessageInterval', 'L'),        # ms between repeated "cannot" messages (EEUIBUpgrade, status buttons)
    76: ('civilizationBuilderPoints', 'L'),     # civilization builder points (EEGameState::Create, editors)
    77: ('wondersForVictoryMax', 'L'),          # the wonders-for-victory choices 1..n (EEGameOptions, lobby)
    78: ('tileStrayDistance', 'F'),             # LocationWayOffMap trigger distance; MoveToTileCentre offset (EEUnitAI)
    79: ('trampleMinDistanceSquared', 'F'),     # -> gPhysicsModelsF: squared distance for a trample hit
    80: ('unitEpochCostFactor', 'F'),           # unit cost growth per epoch past the node's (EETechTreeNode::GetCost)
    81: ('gameSpeedSlowNormal', 'F F2'),        # speed of game speed option 0 / option 1 (EEGameState::Create)
    82: ('gameSpeedFastFastest', 'F F2'),       # speed of option 2 / option 3 (EEGameState::Create)
    83: ('acknowledgementDelay', 'L'),          # ms between acknowledgements (EEPlayer::PlayAcknowledgement)
    84: ('aiSpecialAttackChance', 'F F2'),      # AI flaming arrows on buildings / AI fanaticism (EECPAttackSubGroup)
    85: ('camouflageTiming', 'F L L2'),         # L idle ms before cloaking, L2 ms the cloak lasts, F detection x range
    86: ('specialPowersCategoryCost', 'L'),     # the civ builder's special powers category (EECivilizationManager)
    87: ('reloadTimeRandomRange', 'F F2'),      # min / max random factor on each reload time (EEComplexUnit)
    88: ('fanaticism', 'F F2 L'),               # L duration ms, F hit point share lost, F2 damage factor (GoFanatic)
    89: ('difficultyDamageScale', 'F F2'),      # the two scaled damage tables (EETerrainTypeTable::LoadDamageTables)
    90: ('jitManufacturingCostFactor', 'F'),    # rally-point unit cost factor (EETechTreeNode::GetCost)
    91: ('tradeRateStoneIron', 'F F2'),         # stone / iron base market rate (EEGetTradePrice)
    92: ('tradeRateFoodWood', 'F F2'),          # food / wood base market rate (EEGetTradePrice)
    93: ('jitManufacturingCostFactorDeathmatch', 'F'),  # the same with resources option 4 (EETechTreeNode::GetCost)
    94: ('deathmatchJitManufacturingDelay', 'L'),       # s until the deathmatch JIT buttons open (EEPhysics::Tick)
}
WORLD_VALUES = {'F': 'mFloatValue', 'F2': 'mFloatValue2', 'L': 'mLongValue', 'L2': 'mLongValue2'}
# Text-only row labels (checked: a label must match its row) and the fields each row's readers use.
ROW_NAMES = {'dbworld': {k: n for k, (n, _) in WORLD_ROWS.items()}}
ROW_FIELDS = {'dbworld': {k: [WORLD_VALUES[v] for v in u.split()] for k, (_, u) in WORLD_ROWS.items()}}

# What a script's stats_of / costs_of copies (EEModScript.cpp): every field the game reads of these structs is a
# stat (copied: what the simulation does with the thing) or identity (kept: what the thing is, how it looks and sounds,
# its model's body, its panel and the editor). The group goes by what reads the field, not by its name (several names
# are provisional). specgen.py writes the group and the reason into the specs (the field's `copy` and `why`), cppgen.py
# the stats into EEDataTextSpecs.h; tools/mod_kinds.py check wants every read field of these structs here, with a
# reason, and the mods' own numbers (kModOwnNumbers, EEModTable.cpp) of these names in the same group.
_S, _I = 'stat', 'identity'
COPY_GROUPS = {
    'EEUnitClassRecord': {
        # ---- what it is
        'mName': (_I, 'its name'),
        'mNameStringID': (_I, 'its name shown in the game'),
        'mUnitType': (_I, 'its class: what the game and the scripts name it by, and its roles'),
        'mFamily': (_I, 'its family: which technologies and powers count it in (infantry, aircraft, ...)'),
        'mCategory': (_I, 'what it is in the code (citizen, plane, building, ...): its class of the game'),
        'mEpoch': (_I, 'the epoch it belongs to'),
        'mIsEnabled': (_I, 'whether the game has it at all'),
        'mTechnology': (_I, 'the technology that trains it'),
        'mProjectileType': (_I, 'the unit it fires, set apart from its stats: a shot or a bomb, its flight and gravity, '
                                'and its look'),
        # ---- combat
        'mHitPoints': (_S, 'its hit points'),
        'mAttack': (_S, 'its attack'),
        'mWeapon': (_S, "its weapon: which of the target's armors it hits, and the weapon's to-hit factor"),
        'mAmmoType': (_S, 'its column of the to-hit table: what it hits hard and what hits it (a fighter or a '
                          'fighter-bomber); the computer players and the target finding read it too'),
        'mRange': (_S, 'its range'),
        'mMinRange': (_S, 'its minimum range'),
        'mReloadTime': (_S, 'the time between shots'),
        'mLineOfSight': (_S, 'how far it sees'),
        'mAreaEffect': (_S, 'the radius its attack hits around the target'),
        'mAreaEffectTemplate0': (_S, 'an area effect of its attack'),
        'mAreaEffectTemplate1': (_S, 'an area effect of its attack'),
        'mAreaEffectTemplate2': (_S, 'an area effect of its attack'),
        'mAreaEffectTemplate3': (_S, 'an area effect of its attack'),
        'mFiringArc': (_S, 'the arc it fires in'),
        'mFiresBroadside': (_S, 'it fires sideways (a ship of the line)'),
        'mFiresWhileMoving': (_S, 'it fires while it moves'),
        'mCanAttackGround': (_S, 'it can attack the ground'),
        'mCanFireOverWalls': (_S, 'it fires over walls'),
        'mShootsHigh': (_S, 'it shoots in a high arc'),
        'mIsMelee': (_S, 'it fights hand to hand'),
        'mMissileDelayTime': (_S, 'the delay before its missile leaves'),
        'mAmmunition': (_S, 'how many shots it carries'),
        'mUsesAmmunition': (_S, 'it runs out of shots'),
        'mIsAffectedByGravity': (_S, 'its shots fall'),
        'mCounterKind1': (_S, 'a kind it counters'),
        'mCounterKind2': (_S, 'a kind it counters'),
        'mCounterKind3': (_S, 'a kind it counters'),
        'mFriendlyDamageFactor': (_S, 'the share of its damage its own side takes'),
        'mTargetSearchInterval': (_S, 'how often it looks for a target'),
        'mIsAttackUnit': (_S, 'the computer players use it to attack'),
        'mIsDefenseUnit': (_S, 'the computer players use it to defend'),
        # ---- armor and upgrades
        'mShockArmor': (_S, 'its armor against shock weapons'),
        'mArrowArmor': (_S, 'its armor against arrows'),
        'mPierceArmor': (_S, 'its armor against pierce weapons'),
        'mGunArmor': (_S, 'its armor against guns'),
        'mLaserArmor': (_S, 'its armor against lasers'),
        'mMissileArmor': (_S, 'its armor against missiles'),
        'mCanUpgradeAreaEffect': (_S, 'civilization upgrades can raise its area effect'),
        'mCanUpgradeRepair': (_S, 'civilization upgrades can raise its repair rate'),
        'mCanUpgradeShockArmor': (_S, 'civilization upgrades can raise its shock armor'),
        'mCanUpgradePierceArmor': (_S, 'civilization upgrades can raise its pierce armor'),
        'mCanUpgradeArrowArmor': (_S, 'civilization upgrades can raise its arrow armor'),
        'mCanUpgradeLaserArmor': (_S, 'civilization upgrades can raise its laser armor'),
        'mCanUpgradeGunArmor': (_S, 'civilization upgrades can raise its gun armor'),
        'mCanUpgradeMissileArmor': (_S, 'civilization upgrades can raise its missile armor'),
        'mCanUpgradeRange': (_S, 'civilization upgrades can raise its range'),
        'mUpgradeTableIndex': (_S, 'the civilization upgrades it takes (its row of dbupgrade)'),
        # ---- movement
        'mMaxVelocity': (_S, 'its top speed'),
        'mAcceleration': (_S, 'how fast it speeds up'),
        'mAngularAcceleration': (_S, 'how fast it starts to turn'),
        'mMaxAngularVelocity': (_S, 'how fast it turns'),
        'mTurretMaxAngularVelocity': (_S, 'how fast its turret turns'),
        'mCanFly': (_S, 'it flies'),
        'mFlightTime': (_S, 'how long it stays in the air'),
        'mCruiseAltitude': (_S, 'the height it flies at'),
        'mWaterKind': (_S, 'the water it moves on'),
        'mSlopeSpeedPenalty': (_S, 'how much slopes slow it'),
        'mCanCrossForest': (_S, 'it moves through forest'),
        'mCanMoveOnLand': (_S, 'it moves on land'),
        'mCanMoveOnDeepWater': (_S, 'it moves on deep water'),
        'mCanMoveOnRock': (_S, 'it moves on rock'),
        'mCanMoveOnTerrainType3': (_S, 'it moves on terrain type 3'),
        'mCanMoveOnMud': (_S, 'it moves on mud'),
        'mCanMoveOnRoughGrass': (_S, 'it moves on rough grass'),
        'mCanMoveOnTerrainType7': (_S, 'it moves on terrain type 7'),
        'mCanMoveOnPavement': (_S, 'it moves on pavement'),
        'mCanMoveOnCliffs': (_S, 'it moves on cliffs'),
        'mCanMoveOnShallowWater': (_S, 'it moves on shallow water'),
        'mCanMoveOnSand': (_S, 'it moves on sand'),
        'mCanMoveInSpace': (_S, 'it moves in space'),
        # ---- abilities and behavior
        'mCommand0': (_S, 'an order it takes (patrol, a formation, ...)'),
        'mCommand1': (_S, 'an order it takes'),
        'mCommand2': (_S, 'an order it takes'),
        'mCommand3': (_S, 'an order it takes'),
        'mCommand4': (_S, 'an order it takes'),
        'mCommand5': (_S, 'an order it takes'),
        'mCommand6': (_S, 'an order it takes'),
        'mCommand7': (_S, 'an order it takes'),
        'mCommand8': (_S, 'an order it takes'),
        'mAIScriptName': (_S, 'its action script: how it behaves'),
        'mAIKind': (_S, 'how the computer players count it'),
        'mBehavior': (_S, 'its behavior'),
        'mWorkRate': (_S, 'how fast it builds'),
        'mIronGatherTime': (_S, 'how fast it gathers iron'),
        'mFarmGatherTime': (_S, 'how fast it farms'),
        'mGoldGatherTime': (_S, 'how fast it gathers gold'),
        'mStoneGatherTime': (_S, 'how fast it gathers stone'),
        'mWoodGatherTime': (_S, 'how fast it gathers wood'),
        'mHuntGatherTime': (_S, 'how fast it hunts'),
        'mForageGatherTime': (_S, 'how fast it forages'),
        'mRepairRate': (_S, 'how fast it repairs'),
        'mCarryAmount': (_S, 'how much it carries'),
        'mMaxObjectCarry': (_S, 'how many things it carries'),
        'mHealingPoints': (_S, 'how much it heals'),
        'mHealDelay': (_S, 'the time between its heals'),
        'mHealRange': (_S, 'the range it heals at'),
        'mHealThreshold': (_S, 'how hurt a unit is before it heals it'),
        'mRegeneration': (_S, 'how fast it heals itself'),
        'mConversionRate': (_S, 'how fast it converts'),
        'mConversionResistance': (_S, 'how hard it is to convert'),
        'mMinConversionTime': (_S, 'the shortest time it converts in'),
        'mLeadership': (_S, 'the morale it gives (a hero)'),
        'mPower': (_S, 'its power for special powers'),
        'mPowerRegeneration': (_S, 'how fast its power comes back'),
        'mInfluence': (_S, 'its influence'),
        'mCloakRadius': (_S, 'the radius it cloaks'),
        'mIsCloakable': (_S, 'it can be cloaked'),
        'mDeathSpawnType': (_S, 'the unit it leaves when it dies'),
        'mHasSpecialAttack': (_S, 'it has a special attack'),
        # ---- transport and garrison
        'mTransportSize': (_S, 'the room it takes in a transport'),
        'mTransportCapacity': (_S, 'the room it has for units'),
        'mLoadRange': (_S, 'the range it loads units at'),
        'mUnloadRange': (_S, 'the range it unloads units at'),
        'mGarrisonCapacity': (_S, 'how many units it garrisons'),
        'mInitialGarrisonCount': (_S, 'the units it starts with inside'),
        'mGarrisonBonus': (_S, 'what a garrisoned unit gives it'),
        'mGarrisonTechnology': (_S, 'the technology a unit must have to garrison in it'),
        'mCanGarrison': (_S, 'it can garrison'),
        'mCanEnterLandTransports': (_S, 'it can enter land transports'),
        'mCanEnterAirTransports': (_S, 'it can enter air transports'),
        'mCanEnterSeaTransports': (_S, 'it can enter sea transports'),
        'mCanEnterFortresses': (_S, 'it can enter fortresses'),
        'mCanEnterAirports': (_S, 'it can land at airports'),
        'mCanEnterCarriers': (_S, 'it can land on carriers'),
        'mAirTrafficType': (_S, 'how it lands and takes off'),
        # ---- other rules
        'mPopLimitBonus': (_S, 'the population room it gives'),
        'mWonderBonus': (_S, 'the bonus a wonder gives'),
        'mWonderUnitSet': (_S, "the units a wonder's bonus or a healer's heal is for"),
        'mCanSetRallyPoint': (_S, 'it can set a rally point'),
        'mCanDisband': (_S, 'it can be disbanded'),
        'mIsObstacle': (_S, 'other units go around it'),
        'mResourceType': (_S, 'the resource it holds'),
        'mResourceAmount': (_S, 'how much of it it holds'),
        # ---- how it looks and sounds
        'mGraphic': (_I, 'its model'),
        'mButton': (_I, 'its button'),
        'mScale': (_I, "its model's size"),
        'mSelectionSize': (_I, 'its selection circle'),
        'mShadowScale': (_I, 'its shadow'),
        'mMiniMapColor': (_I, 'its color on the minimap'),
        'mCreationSound': (_I, 'a sound'),
        'mAcknowledgeSound1': (_I, 'a sound'),
        'mAcknowledgeSound2': (_I, 'a sound'),
        'mSelectionSound1': (_I, 'a sound'),
        'mSelectionSound2': (_I, 'a sound'),
        'mDeathSound': (_I, 'a sound'),
        'mDeathEffect': (_I, 'a picture: its death'),
        'mDamageEffect': (_I, 'a picture: its damage'),
        'mMuzzleFlashEffect': (_I, 'a picture: its muzzle flash'),
        'mTrailEffect': (_I, 'a picture: its trail'),
        'mRippleEffect': (_I, 'a picture: its ripples'),
        'mSplashEffect': (_I, 'a picture: its splash'),
        'mHealEffect': (_I, 'a picture: while it is healed'),
        'mImpactSparksEffect': (_I, 'a picture: sparks where it is hit'),
        'mImpactBloodEffect': (_I, 'a picture: blood where it is hit'),
        'mAttachedEffect': (_I, 'a picture on it'),
        'mCreationEffect': (_I, 'a picture: when it is made'),
        'mSpecialAttackEffect': (_I, 'a picture: its special attack'),
        'mShotEffect': (_I, 'a picture: its shot'),
        'mLeprosyEffect': (_I, "a picture: when leprosy hits it (the power is the power's own)"),
        'mPlagueEffect': (_I, "a picture: when plague hits it (the power is the power's own)"),
        'mMoraleEffect': (_I, "a picture: when a morale power hits it (the power is the power's own)"),
        'mPulseCannonEffect': (_I, "a picture: when a pulse cannon hits it (the power is the power's own)"),
        'mBattleCryEffect': (_I, "a picture: when a battle cry hits it (the power is the power's own)"),
        'mShellHoleEffect': (_I, 'a picture: its shell holes'),
        'mBloodStainEffect': (_I, 'a picture: its blood stains'),
        # ---- its model's body
        'mTileSize': (_I, "its footprint (a building's)"),
        'mOuterCollisionSphere': (_I, "its model's size: selection, blocking, formation spacing"),
        'mInnerCollisionSphere': (_I, "its model's size: blocking and paths"),
        'mIsCollidable': (_I, 'its model blocks others'),
        'mBlocksTile': (_I, 'its model blocks its tile'),
        'mFacingOffset': (_I, "its model's facing"),
        'mPitchesWithTerrain': (_I, 'its model tilts with the ground'),
        'mRollsWithTerrain': (_I, 'its model rolls with the ground'),
        'mMaxRoll': (_I, 'how far its model banks'),
        'mBobPitch': (_I, 'how its model bobs'),
        'mBobHeight': (_I, 'how its model bobs'),
        'mFacesCamera': (_I, 'its model faces the camera'),
        'mLaunchPitch': (_I, "a bomb's or a missile's own launch angle"),
        'mOverlapUnitSet': (_I, 'the units its model may overlap'),
        'mBuildsOnElevation': (_I, 'its model stands on raised ground'),
        'mScaffoldingType': (_I, 'its scaffolding while built'),
        'mDeathType': (_I, 'its corpse'),
        'mRottingTime': (_I, 'how long its corpse stays'),
        'mIsDecoration': (_I, 'it is scenery'),
        'mPackedType': (_I, 'the unit it packs into'),
        'mRemainsType': (_I, 'its remains'),
        # ---- its panel and the editor
        'mNumAttributes': (_I, 'its panel: how many things it builds or researches'),
        'mAttributes': (_I, 'its panel: what it builds or researches'),
        'mIsVital': (_I, 'the game is lost without it'),
        'mIsDeletable': (_I, 'the player can delete it'),
        'mIsPlayerPlaceable': (_I, 'the editor places it for a player'),
        'mIsGaiaPlaceable': (_I, 'the editor places it for nature'),
        'mIsScenarioSelectable': (_I, 'the editor lists it'),
        'mIsExpansionUnit': (_I, "the expansion's unit"),
        'mIsInactive': (_I, 'it stands idle'),
    },
    'EETechTreeRecord': {
        'mCost2': (_S, 'its food cost'),
        'mCost3': (_S, 'its wood cost'),
        'mCost4': (_S, 'its stone cost'),
        'mCost5': (_S, 'its gold cost'),
        'mCost6': (_S, 'its iron cost'),
        'mBuildTime': (_S, 'its research or training time'),
        **{k: (_I, 'what it is, unlocks or makes, and where') for k in (
            'mID', 'mEpoch', 'mObsoleteEpoch', 'mResearchedEvent', 'mObsoleteEvent', 'mPrerequisite1',
            'mPrerequisite2', 'mPrerequisite3', 'mPrerequisite4', 'mUnitClass', 'mButton', 'mMakesUnit',
            'mCountsTowardEpoch', 'mNameID', 'mKind', 'mCostResource', 'mRequiredStatistic',
            'mRequiredStatisticValue', 'mCalamity', 'mHotKey', 'mFactor1', 'mFactor2', 'mFactor3', 'mFactor4',
            'mShowInEditor', 'mObsoletedByDefault', 'mNextEpoch', 'mRequiredSOL', 'mFirstNodeID',
            'mDefaultUnitClass', 'mAvailableWithEpoch', 'mResearchedWithEpoch')},
    },
}
