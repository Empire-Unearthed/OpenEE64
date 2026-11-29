// ee/EEMessageID.h (RECONSTRUCTION). Named integer constants; each comment gives the evidence for its name;
// (provisional name) marks an inferred one.
#ifndef EE_EEMESSAGEID_H
#define EE_EEMESSAGEID_H

// Game network message type ids (NEMessage::mType, EEMessage ctor): EEMessage::BuildEEMessage case -> new EEM<Name>; each EEM ctor passes its id.
enum EEMessageID {
    kMessageEdictProposal = 0x41,                     // RTTI .?AVEEMEdictProposal@@; EEMEdictProposal ctor passes 0x41 / EEMessage::BuildEEMessage case 0x41 -> new EEMEdictProposal
    kMessageEdictVote = 0x42,                         // RTTI .?AVEEMEdictVote@@; EEMEdictVote ctor passes 0x42 / EEMessage::BuildEEMessage case 0x42 -> new EEMEdictVote
    kMessageNewEdictEnacted = 0x43,                   // RTTI .?AVEEMNewEdictEnacted@@; EEMNewEdictEnacted ctor passes 0x43 / EEMessage::BuildEEMessage case 0x43 -> new EEMNewEdictEnacted
    kMessagePayTribute = 0x44,                        // RTTI .?AVEEMPayTribute@@; EEMPayTribute ctor passes 0x44 / EEMessage::BuildEEMessage case 0x44 -> new EEMPayTribute
    kMessageEdictPreProposal = 0x46,                  // RTTI .?AVEEMEdictPreProposal@@; EEMEdictPreProposal ctor passes 0x46 / EEMessage::BuildEEMessage case 0x46 -> new EEMEdictPreProposal
    kMessageEdictPreProposalResponse = 0x47,          // RTTI .?AVEEMEdictPreProposalResponse@@; EEMEdictPreProposalResponse ctor passes 0x47 / EEMessage::BuildEEMessage case 0x47 -> new EEMEdictPreProposalResponse
    kMessageSelectUnit = 0x48,                        // RTTI .?AVEEMSelectUnit@@; EEMSelectUnit ctor passes 0x48 / EEMessage::BuildEEMessage case 0x48 -> new EEMSelectUnit
    kMessageAddUnitToSelectedGroup = 0x49,            // RTTI .?AVEEMAddUnitToSelectedGroup@@; EEMAddUnitToSelectedGroup ctor passes 0x49 / EEMessage::BuildEEMessage case 0x49 -> new EEMAddUnitToSelectedGroup
    kMessageRemoveUnitFromSelectedGroup = 0x4a,       // RTTI .?AVEEMRemoveUnitFromSelectedGroup@@; EEMRemoveUnitFromSelectedGroup ctor passes 0x4a / EEMessage::BuildEEMessage case 0x4a -> new EEMRemoveUnitFromSelectedGroup
    kMessageUnselectAllUnits = 0x4b,                  // RTTI .?AVEEMUnselectAllUnits@@; EEMUnselectAllUnits ctor passes 0x4b / EEMessage::BuildEEMessage case 0x4b -> new EEMUnselectAllUnits
    kMessageAttackUnit = 0x4c,                        // RTTI .?AVEEMAttackUnit@@; EEMAttackUnit ctor passes 0x4c / EEMessage::BuildEEMessage case 0x4c -> new EEMAttackUnit
    kMessagePathTo = 0x4d,                            // RTTI .?AVEEMPathTo@@; EEMPathTo ctor passes 0x4d / EEMessage::BuildEEMessage case 0x4d -> new EEMPathTo
    kMessageSelectUnits = 0x4e,                       // RTTI .?AVEEMSelectUnits@@; EEMSelectUnits ctor passes 0x4e / EEMessage::BuildEEMessage case 0x4e -> new EEMSelectUnits
    kMessageAddUnitsToSelectedGroup = 0x4f,           // RTTI .?AVEEMAddUnitsToSelectedGroup@@; EEMAddUnitsToSelectedGroup ctor passes 0x4f / EEMessage::BuildEEMessage case 0x4f -> new EEMAddUnitsToSelectedGroup
    kMessageAddAndRemoveUnitsFromSelectedGroup = 0x50,  // RTTI .?AVEEMAddAndRemoveUnitsFromSelectedGroup@@; EEMAddAndRemoveUnitsFromSelectedGroup ctor passes 0x50 / EEMessage::BuildEEMessage case 0x50 -> new EEMAddAndRemoveUnitsFromSelectedGroup
    kMessageGatherResource = 0x51,                    // RTTI .?AVEEMGatherResource@@; EEMGatherResource ctor passes 0x51 / EEMessage::BuildEEMessage case 0x51 -> new EEMGatherResource
    kMessageResearchTechnology = 0x52,                // RTTI .?AVEEMResearchTechnology@@; EEMResearchTechnology ctor passes 0x52 / EEMessage::BuildEEMessage case 0x52 -> new EEMResearchTechnology
    kMessageRemoveTechnology = 0x53,                  // RTTI .?AVEEMRemoveTechnology@@; EEMRemoveTechnology ctor passes 0x53 / EEMessage::BuildEEMessage case 0x53 -> new EEMRemoveTechnology
    kMessageSetWaterLevel = 0x54,                     // RTTI .?AVEEMSetWaterLevel@@; EEMSetWaterLevel ctor passes 0x54 / EEMessage::BuildEEMessage case 0x54 -> new EEMSetWaterLevel
    kMessageMakeWorldVisible = 0x55,                  // RTTI .?AVEEMMakeWorldVisible@@; EEMMakeWorldVisible ctor passes 0x55 / EEMessage::BuildEEMessage case 0x55 -> new EEMMakeWorldVisible
    kMessageBuildUnit = 0x56,                         // RTTI .?AVEEMBuildUnit@@; EEMBuildUnit ctor passes 0x56 / EEMessage::BuildEEMessage case 0x56 -> new EEMBuildUnit
    kMessageRepairUnit = 0x57,                        // RTTI .?AVEEMRepairUnit@@; EEMRepairUnit ctor passes 0x57 / EEMessage::BuildEEMessage case 0x57 -> new EEMRepairUnit
    kMessageHaltSelectedGroup = 0x58,                 // RTTI .?AVEEMHaltSelectedGroup@@; EEMHaltSelectedGroup ctor passes 0x58 / EEMessage::BuildEEMessage case 0x58 -> new EEMHaltSelectedGroup
    kMessageBuildWall = 0x59,                         // RTTI .?AVEEMBuildWall@@; EEMBuildWall ctor passes 0x59 / EEMessage::BuildEEMessage case 0x59 -> new EEMBuildWall
    kMessageChat = 0x5a,                              // RTTI .?AVEEMChat@@; EEMChat ctor passes 0x5a / EEMessage::BuildEEMessage case 0x5a -> new EEMChat
    kMessageFullPlayerInformation = 0x5b,             // RTTI .?AVEEMFullPlayerInformation@@; EEMFullPlayerInformation ctor passes 0x5b / EEMessage::BuildEEMessage case 0x5b -> new EEMFullPlayerInformation
    kMessageKillUnit = 0x5c,                          // RTTI .?AVEEMKillUnit@@; EEMKillUnit ctor passes 0x5c / EEMessage::BuildEEMessage case 0x5c -> new EEMKillUnit
    kMessageStartLoading = 0x5d,                      // RTTI .?AVEEMStartLoading@@; EEMStartLoading ctor passes 0x5d / EEMessage::BuildEEMessage case 0x5d -> new EEMStartLoading
    kMessageStartLoadingResponse = 0x5e,              // RTTI .?AVEEMStartLoadingResponse@@; EEMStartLoadingResponse ctor passes 0x5e / EEMessage::BuildEEMessage case 0x5e -> new EEMStartLoadingResponse
    kMessageGameSpeed = 0x5f,                         // RTTI .?AVEEMGameSpeed@@; EEMGameSpeed ctor passes 0x5f / EEMessage::BuildEEMessage case 0x5f -> new EEMGameSpeed
    kMessageGameOptions = 0x60,                       // RTTI .?AVEEMGameOptions@@; EEMGameOptions ctor passes 0x60 / EEMessage::BuildEEMessage case 0x60 -> new EEMGameOptions
    kMessageDropoffResource = 0x61,                   // RTTI .?AVEEMDropoffResource@@; EEMDropoffResource ctor passes 0x61 / EEMessage::BuildEEMessage case 0x61 -> new EEMDropoffResource
    kMessageToggleDayNight = 0x62,                    // RTTI .?AVEEMToggleDayNight@@; EEMToggleDayNight ctor passes 0x62 / EEMessage::BuildEEMessage case 0x62 -> new EEMToggleDayNight
    kMessageSnapToDaylight = 0x63,                    // RTTI .?AVEEMSnapToDaylight@@; EEMSnapToDaylight ctor passes 0x63 / EEMessage::BuildEEMessage case 0x63 -> new EEMSnapToDaylight
    kMessageLoadOrSaveGame = 0x64,                    // RTTI .?AVEEMLoadOrSaveGame@@; EEMLoadOrSaveGame ctor passes 0x64 / EEMessage::BuildEEMessage case 0x64 -> new EEMLoadOrSaveGame
    kMessageToggleCollisionDetection = 0x65,          // RTTI .?AVEEMToggleCollisionDetection@@; EEMToggleCollisionDetection ctor passes 0x65 / EEMessage::BuildEEMessage case 0x65 -> new EEMToggleCollisionDetection
    kMessageSetRallyGoal = 0x66,                      // RTTI .?AVEEMSetRallyGoal@@; EEMSetRallyGoal ctor passes 0x66 / EEMessage::BuildEEMessage case 0x66 -> new EEMSetRallyGoal
    kMessageLoadTransport = 0x67,                     // RTTI .?AVEEMLoadTransport@@; EEMLoadTransport ctor passes 0x67 / EEMessage::BuildEEMessage case 0x67 -> new EEMLoadTransport
    kMessageUnloadTransport = 0x68,                   // RTTI .?AVEEMUnloadTransport@@; EEMUnloadTransport ctor passes 0x68 / EEMessage::BuildEEMessage case 0x68 -> new EEMUnloadTransport
    kMessagePlayerSlotInfo = 0x6a,                    // RTTI .?AVEEMPlayerSlotInfo@@; EEMPlayerSlotInfo ctor passes 0x6a / EEMessage::BuildEEMessage case 0x6a -> new EEMPlayerSlotInfo
    kMessageHackANewUnit = 0x6b,                      // RTTI .?AVEEMHackANewUnit@@; EEMHackANewUnit ctor passes 0x6b / EEMessage::BuildEEMessage case 0x6b -> new EEMHackANewUnit
    kMessageIncrementEpic = 0x6c,                     // RTTI .?AVEEMIncrementEpic@@; EEMIncrementEpic ctor passes 0x6c / EEMessage::BuildEEMessage case 0x6c -> new EEMIncrementEpic
    kMessageRecordFrames = 0x6d,                      // RTTI .?AVEEMRecordFrames@@; EEMRecordFrames ctor passes 0x6d / EEMessage::BuildEEMessage case 0x6d -> new EEMRecordFrames
    kMessageCameraLocationInfo = 0x6e,                // RTTI .?AVEEMCameraLocationInfo@@; EEMCameraLocationInfo ctor passes 0x6e / EEMessage::BuildEEMessage case 0x6e -> new EEMCameraLocationInfo
    kMessageZoomInfo = 0x6f,                          // RTTI .?AVEEMZoomInfo@@; EEMZoomInfo ctor passes 0x6f / EEMessage::BuildEEMessage case 0x6f -> new EEMZoomInfo
    kMessageAttackPlayers = 0x70,                     // RTTI .?AVEEMAttackPlayers@@; EEMAttackPlayers ctor passes 0x70 / EEMessage::BuildEEMessage case 0x70 -> new EEMAttackPlayers
    kMessageLoadUnitData = 0x71,                      // RTTI .?AVEEMLoadUnitData@@; EEMLoadUnitData ctor passes 0x71 / EEMessage::BuildEEMessage case 0x71 -> new EEMLoadUnitData
    kMessageAddPatrolPoint = 0x72,                    // RTTI .?AVEEMAddPatrolPoint@@; EEMAddPatrolPoint ctor passes 0x72 / EEMessage::BuildEEMessage case 0x72 -> new EEMAddPatrolPoint
    kMessagePatrol = 0x73,                            // RTTI .?AVEEMPatrol@@; EEMPatrol ctor passes 0x73 / EEMessage::BuildEEMessage case 0x73 -> new EEMPatrol
    kMessageSelectPatrolGroup = 0x74,                 // RTTI .?AVEEMSelectPatrolGroup@@; EEMSelectPatrolGroup ctor passes 0x74 / EEMessage::BuildEEMessage case 0x74 -> new EEMSelectPatrolGroup
    kMessageCastCalamity = 0x75,                      // RTTI .?AVEEMCastCalamity@@; EEMCastCalamity ctor passes 0x75 / EEMessage::BuildEEMessage case 0x75 -> new EEMCastCalamity
    kMessageAlwaysAddUnitToSelectedGroup = 0x76,      // RTTI .?AVEEMAlwaysAddUnitToSelectedGroup@@; EEMAlwaysAddUnitToSelectedGroup ctor passes 0x76 / EEMessage::BuildEEMessage case 0x76 -> new EEMAlwaysAddUnitToSelectedGroup
    kMessageImproveUnit = 0x77,                       // RTTI .?AVEEMImproveUnit@@; EEMImproveUnit ctor passes 0x77 / EEMessage::BuildEEMessage case 0x77 -> new EEMImproveUnit
    kMessageChangeFormation = 0x78,                   // RTTI .?AVEEMChangeFormation@@; EEMChangeFormation ctor passes 0x78 / EEMessage::BuildEEMessage case 0x78 -> new EEMChangeFormation
    kMessageExplore = 0x79,                           // RTTI .?AVEEMExplore@@; EEMExplore ctor passes 0x79 / EEMessage::BuildEEMessage case 0x79 -> new EEMExplore
    kMessageUpdatePingStat = 0x7a,                    // RTTI .?AVEEMUpdatePingStat@@; EEMUpdatePingStat ctor passes 0x7a / EEMessage::BuildEEMessage case 0x7a -> new EEMUpdatePingStat
    kMessageLoadGarrison = 0x7b,                      // RTTI .?AVEEMLoadGarrison@@; EEMLoadGarrison ctor passes 0x7b / EEMessage::BuildEEMessage case 0x7b -> new EEMLoadGarrison
    kMessageMigrationSlotInfo = 0x7c,                 // RTTI .?AVEEMMigrationSlotInfo@@; EEMMigrationSlotInfo ctor passes 0x7c / EEMessage::BuildEEMessage case 0x7c -> new EEMMigrationSlotInfo
    kMessageInGameChat = 0x7d,                        // RTTI .?AVEEMInGameChat@@; EEMInGameChat ctor passes 0x7d / EEMessage::BuildEEMessage case 0x7d -> new EEMInGameChat
    kMessageCivUpgradesRequested = 0x7e,              // RTTI .?AVEEMCivUpgradesRequested@@; EEMCivUpgradesRequested ctor passes 0x7e / EEMessage::BuildEEMessage case 0x7e -> new EEMCivUpgradesRequested
    kMessageCivUpgradesPurchased = 0x7f,              // RTTI .?AVEEMCivUpgradesPurchased@@; EEMCivUpgradesPurchased ctor passes 0x7f / EEMessage::BuildEEMessage case 0x7f -> new EEMCivUpgradesPurchased
    kMessageSetAirportCommand = 0x80,                 // RTTI .?AVEEMSetAirportCommand@@; EEMSetAirportCommand ctor passes 0x80 / EEMessage::BuildEEMessage case 0x80 -> new EEMSetAirportCommand
    kMessageReplantFarms = 0x81,                      // RTTI .?AVEEMReplantFarms@@; EEMReplantFarms ctor passes 0x81 / EEMessage::BuildEEMessage case 0x81 -> new EEMReplantFarms
    kMessageSavedGroupAddSelection = 0x82,            // RTTI .?AVEEMSavedGroupAddSelection@@; EEMSavedGroupAddSelection ctor passes 0x82 / EEMessage::BuildEEMessage case 0x82 -> new EEMSavedGroupAddSelection
    kMessageSavedGroupCreate = 0x83,                  // RTTI .?AVEEMSavedGroupCreate@@; EEMSavedGroupCreate ctor passes 0x83 / EEMessage::BuildEEMessage case 0x83 -> new EEMSavedGroupCreate
    kMessageSavedGroupSelect = 0x84,                  // RTTI .?AVEEMSavedGroupSelect@@; EEMSavedGroupSelect ctor passes 0x84 / EEMessage::BuildEEMessage case 0x84 -> new EEMSavedGroupSelect
    kMessageCheatCode = 0x85,                         // RTTI .?AVEEMCheatCode@@; EEMCheatCode ctor passes 0x85 / EEMessage::BuildEEMessage case 0x85 -> new EEMCheatCode
    kMessageBuildGate = 0x86,                         // RTTI .?AVEEMBuildGate@@; EEMBuildGate ctor passes 0x86 / EEMessage::BuildEEMessage case 0x86 -> new EEMBuildGate
    kMessageClearAirportCommands = 0x87,              // RTTI .?AVEEMClearAirportCommands@@; EEMClearAirportCommands ctor passes 0x87 / EEMessage::BuildEEMessage case 0x87 -> new EEMClearAirportCommands
    kMessageEnterShiftMode = 0x88,                    // RTTI .?AVEEMEnterShiftMode@@; EEMEnterShiftMode ctor passes 0x88 / EEMessage::BuildEEMessage case 0x88 -> new EEMEnterShiftMode
    kMessageExitShiftMode = 0x89,                     // RTTI .?AVEEMExitShiftMode@@; EEMExitShiftMode ctor passes 0x89 / EEMessage::BuildEEMessage case 0x89 -> new EEMExitShiftMode
    kMessageStopActiveGroup = 0x8a,                   // RTTI .?AVEEMStopActiveGroup@@; EEMStopActiveGroup ctor passes 0x8a / EEMessage::BuildEEMessage case 0x8a -> new EEMStopActiveGroup
    kMessageRemoveImprovement = 0x8b,                 // RTTI .?AVEEMRemoveImprovement@@; EEMRemoveImprovement ctor passes 0x8b / EEMessage::BuildEEMessage case 0x8b -> new EEMRemoveImprovement
    kMessageLockUnlock = 0x8c,                        // RTTI .?AVEEMLockUnlock@@; EEMLockUnlock ctor passes 0x8c / EEMessage::BuildEEMessage case 0x8c -> new EEMLockUnlock
    kMessageChangeSelectedUnitCollisionSphere = 0x8d,  // RTTI .?AVEEMChangeSelectedUnitCollisionSphere@@; EEMChangeSelectedUnitCollisionSphere ctor passes 0x8d / EEMessage::BuildEEMessage case 0x8d -> new EEMChangeSelectedUnitCollisionSphere
    kMessageIncrementRallyTimer = 0x8e,               // RTTI .?AVEEMIncrementRallyTimer@@; EEMIncrementRallyTimer ctor passes 0x8e / EEMessage::BuildEEMessage case 0x8e -> new EEMIncrementRallyTimer
    kMessageSmartFarmers = 0x8f,                      // RTTI .?AVEEMSmartFarmers@@; EEMSmartFarmers ctor passes 0x8f / EEMessage::BuildEEMessage case 0x8f -> new EEMSmartFarmers
    kMessageReturnToBase = 0x90,                      // RTTI .?AVEEMReturnToBase@@; EEMReturnToBase ctor passes 0x90 / EEMessage::BuildEEMessage case 0x90 -> new EEMReturnToBase
    kMessageGameRestarting = 0x91,                    // RTTI .?AVEEMGameRestarting@@; EEMGameRestarting ctor passes 0x91 / EEMessage::BuildEEMessage case 0x91 -> new EEMGameRestarting
    kMessageHealUnit = 0x92,                          // RTTI .?AVEEMHealUnit@@; EEMHealUnit ctor passes 0x92 / EEMessage::BuildEEMessage case 0x92 -> new EEMHealUnit
    kMessageSavedGroupClear = 0x93,                   // RTTI .?AVEEMSavedGroupClear@@; EEMSavedGroupClear ctor passes 0x93 / EEMessage::BuildEEMessage case 0x93 -> new EEMSavedGroupClear
    kMessageLoadPercent = 0x94,                       // RTTI .?AVEEMLoadPercent@@; EEMLoadPercent ctor passes 0x94 / EEMessage::BuildEEMessage case 0x94 -> new EEMLoadPercent
    kMessageImmediateCargoUnload = 0x95,              // RTTI .?AVEEMImmediateCargoUnload@@; EEMImmediateCargoUnload ctor passes 0x95 / EEMessage::BuildEEMessage case 0x95 -> new EEMImmediateCargoUnload
    kMessageSelectTheseUnits = 0x96,                  // RTTI .?AVEEMSelectTheseUnits@@; EEMSelectTheseUnits ctor passes 0x96 / EEMessage::BuildEEMessage case 0x96 -> new EEMSelectTheseUnits
    kMessageLoadMainScreen = 0x97,                    // RTTI .?AVEEMLoadMainScreen@@; EEMLoadMainScreen ctor passes 0x97 / EEMessage::BuildEEMessage case 0x97 -> new EEMLoadMainScreen
    kMessageLoadMainScreenResponse = 0x98,            // RTTI .?AVEEMLoadMainScreenResponse@@; EEMLoadMainScreenResponse ctor passes 0x98 / EEMessage::BuildEEMessage case 0x98 -> new EEMLoadMainScreenResponse
    kMessageSetDiplomaticStance = 0x99,               // RTTI .?AVEEMSetDiplomaticStance@@; EEMSetDiplomaticStance ctor passes 0x99 / EEMessage::BuildEEMessage case 0x99 -> new EEMSetDiplomaticStance
    kMessageLoadOrSaveGameResponse = 0x9a,            // RTTI .?AVEEMLoadOrSaveGameResponse@@; EEMLoadOrSaveGameResponse ctor passes 0x9a / EEMessage::BuildEEMessage case 0x9a -> new EEMLoadOrSaveGameResponse
    kMessageAddRemoveResources = 0x9b,                // RTTI .?AVEEMAddRemoveResources@@; EEMAddRemoveResources ctor passes 0x9b / EEMessage::BuildEEMessage case 0x9b -> new EEMAddRemoveResources
    kMessageSendFlare = 0x9c,                         // RTTI .?AVEEMSendFlare@@; EEMSendFlare ctor passes 0x9c / EEMessage::BuildEEMessage case 0x9c -> new EEMSendFlare
    kMessageEndCinematic = 0x9d,                      // RTTI .?AVEEMEndCinematic@@; EEMEndCinematic ctor passes 0x9d (not built by BuildEEMessage)
    kMessageSetUnitBehavior = 0x9e,                   // RTTI .?AVEEMSetUnitBehavior@@; EEMSetUnitBehavior ctor passes 0x9e / EEMessage::BuildEEMessage case 0x9e -> new EEMSetUnitBehavior
    kMessageAttackGround = 0x9f,                      // RTTI .?AVEEMAttackGround@@; EEMAttackGround ctor passes 0x9f / EEMessage::BuildEEMessage case 0x9f -> new EEMAttackGround
    kMessageScrambleAircraft = 0xa0,                  // RTTI .?AVEEMScrambleAircraft@@; EEMScrambleAircraft ctor passes 0xa0 / EEMessage::BuildEEMessage case 0xa0 -> new EEMScrambleAircraft
    kMessageSelectPlayerChatType = 0xa1,              // RTTI .?AVEEMSelectPlayerChatType@@; EEMSelectPlayerChatType ctor passes 0xa1 / EEMessage::BuildEEMessage case 0xa1 -> new EEMSelectPlayerChatType
    kMessageSelectCustomPlayerForChat = 0xa2,         // RTTI .?AVEEMSelectCustomPlayerForChat@@; EEMSelectCustomPlayerForChat ctor passes 0xa2 / EEMessage::BuildEEMessage case 0xa2 -> new EEMSelectCustomPlayerForChat
    kMessageResign = 0xa3,                            // RTTI .?AVEEMResign@@; EEMResign ctor passes 0xa3 / EEMessage::BuildEEMessage case 0xa3 -> new EEMResign
    kMessageDisband = 0xa4,                           // RTTI .?AVEEMDisband@@; EEMDisband ctor passes 0xa4 / EEMessage::BuildEEMessage case 0xa4 -> new EEMDisband
    kMessageSelfDestruct = 0xa5,                      // RTTI .?AVEEMSelfDestruct@@; EEMSelfDestruct ctor passes 0xa5 / EEMessage::BuildEEMessage case 0xa5 -> new EEMSelfDestruct
    kMessageReportStatistics = 0xa6,                  // RTTI .?AVEEMReportStatistics@@; EEMReportStatistics ctor passes 0xa6 / EEMessage::BuildEEMessage case 0xa6 -> new EEMReportStatistics
    kMessageCivTimerExpired = 0xa7,                   // RTTI .?AVEEMCivTimerExpired@@; EEMCivTimerExpired ctor passes 0xa7 / EEMessage::BuildEEMessage case 0xa7 -> new EEMCivTimerExpired
    kMessageLagStatus = 0xa8,                         // RTTI .?AVEEMLagStatus@@; EEMLagStatus ctor passes 0xa8 / EEMessage::BuildEEMessage case 0xa8 -> new EEMLagStatus
    kMessageFullGameOptions = 0xa9,                   // RTTI .?AVEEMFullGameOptions@@; EEMFullGameOptions ctor passes 0xa9 / EEMessage::BuildEEMessage case 0xa9 -> new EEMFullGameOptions
    kMessagePlayerInformation = 0xaa,                 // RTTI .?AVEEMPlayerInformation@@; EEMPlayerInformation ctor passes 0xaa / EEMessage::BuildEEMessage case 0xaa -> new EEMPlayerInformation
    // DEVIATION (AoC as a mod): Art of Conquest's four kinds, declared in both games (a mod's module registers its
    // message classes by them: gMessageClasses)
    kMessagePackUnpack = 0xab,                         // RTTI .?AVEEMPackUnpack@@; EEMPackUnpack ctor passes 0xab / EEMessage::BuildEEMessage case 0xab -> new EEMPackUnpack
    kMessageGoFanatic = 0xac,                          // RTTI .?AVEEMGoFanatic@@; EEMGoFanatic ctor passes 0xac / EEMessage::BuildEEMessage case 0xac -> new EEMGoFanatic
    kMessageJITManufacturing = 0xad,                   // RTTI .?AVEEMJITManufacturing@@; EEMJITManufacturing ctor passes 0xad / EEMessage::BuildEEMessage case 0xad -> new EEMJITManufacturing
    kMessageExchangeResources = 0xae,                  // RTTI .?AVEEMExchangeResources@@; EEMExchangeResources ctor passes 0xae / EEMessage::BuildEEMessage case 0xae -> new EEMExchangeResources
};

#endif // EE_EEMESSAGEID_H
